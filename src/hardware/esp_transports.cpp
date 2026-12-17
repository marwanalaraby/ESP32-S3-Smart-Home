#include "esp_transports.h"
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rmt.h>
#include <soc/gpio_struct.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <atomic>
#include <cstring>

namespace hardware {
class EspGpio final : public GpioTransport {
  public:
    bool preload(std::uint8_t p, bool high) override { return write(p, high); }
    bool output(std::uint8_t p) override {
        return gpio_set_direction(static_cast<gpio_num_t>(p), GPIO_MODE_OUTPUT) == ESP_OK;
    }
    bool write(std::uint8_t p, bool high) override {
        return gpio_set_level(static_cast<gpio_num_t>(p), high ? 1 : 0) == ESP_OK;
    }
    bool orderedMask(std::uint32_t clear, std::uint32_t set) override {
        if (((clear | set) & ~MotorDriver::ownedMask()) || (clear & set))
            return false;
        GPIO.out_w1tc = clear; // No RMW: unrelated output owners are preserved.
        GPIO.out_w1ts = set;
        return true;
    }
};

class EspI2c final : public I2cTransport {
  public:
    bool begin() override {
        if (started_)
            return true;
        if (attempted_)
            return false;
        attempted_ = true;
        jobs_ = xQueueCreate(1, sizeof(I2cJob));
        replies_ = xQueueCreate(1, sizeof(I2cReply));
        if (!jobs_ || !replies_)
            return false;
        started_ =
            xTaskCreatePinnedToCore(entry, "smart-home-i2c", 4096, this, 1, nullptr, 0) == pdPASS;
        return started_;
    }
    bool submit(const I2cJob &job) override {
        return started_ && xQueueSend(jobs_, &job, 0) == pdTRUE;
    }
    bool take(I2cReply &r) override { return replies_ && xQueueReceive(replies_, &r, 0) == pdTRUE; }

  private:
    static void entry(void *p) { static_cast<EspI2c *>(p)->worker(); }
    void worker() {
        I2cJob job;
        std::uint32_t lastToken = 0, lastGeneration = 0;
        for (;;) {
            if (xQueueReceive(jobs_, &job, portMAX_DELAY) != pdTRUE)
                continue;
            I2cReply reply;
            reply.token = job.token;
            reply.generation = job.generation;
            const bool valid = job.generation > lastGeneration ||
                               (job.generation == lastGeneration && job.token > lastToken);
            if (valid && job.token && job.generation) {
                lastToken = job.token;
                lastGeneration = job.generation;
                if (job.action.kind == m6::BhActionKind::BeginBus) {
                    Wire.setTimeOut(10);
                    // This worker is the only Wire owner for the lifetime of the app.
                    reply.success = Wire.begin(11, 12, 100000);
                } else if (job.action.kind == m6::BhActionKind::WriteCommand) {
                    Wire.beginTransmission(0x23);
                    const bool wrote = Wire.write(job.action.command) == 1;
                    const auto error = Wire.endTransmission(true);
                    reply.success = wrote && error == 0;
                } else if (job.action.kind == m6::BhActionKind::ReadSample) {
                    const auto count = Wire.requestFrom(static_cast<std::uint8_t>(0x23),
                                                        static_cast<std::size_t>(2), true);
                    reply.success = count == 2 && Wire.available() >= 2;
                    if (reply.success) {
                        const int a = Wire.read(), b = Wire.read();
                        reply.success = a >= 0 && b >= 0;
                        if (reply.success)
                            reply.raw = static_cast<std::uint16_t>((a << 8) | b);
                    }
                }
            }
            reply.completedAt = millis();
            reply.quiescent = true;
            // One outstanding action: a terminal packet cannot be replaced by a
            // second action. No task deletion/forced unlock on a hung Wire call.
            xQueueSend(replies_, &reply, portMAX_DELAY);
        }
    }
    QueueHandle_t jobs_ = nullptr, replies_ = nullptr;
    bool attempted_ = false, started_ = false;
};

class EspRmt final : public RmtTransport {
  public:
    bool begin() override {
        if (started_)
            return true;
        if (attempted_)
            return false;
        attempted_ = true;
        jobs_ = xQueueCreate(1, sizeof(RgbJob));
        replies_ = xQueueCreate(1, sizeof(RgbReply));
        if (!jobs_ || !replies_)
            return false;
        started_ =
            xTaskCreatePinnedToCore(entry, "smart-home-rgb", 4096, this, 1, nullptr, 0) == pdPASS;
        return started_;
    }
    bool ready() const override { return ready_.load(); }
    bool submit(const RgbJob &job) override {
        return ready_.load() && xQueueSend(jobs_, &job, 0) == pdTRUE;
    }
    bool take(RgbReply &reply) override {
        return replies_ && xQueueReceive(replies_, &reply, 0) == pdTRUE;
    }
    void abort(std::uint32_t id) override { abortId_.store(id); }

  private:
    static void entry(void *p) { static_cast<EspRmt *>(p)->worker(); }
    void worker() {
        rmt_config_t c = {};
        c.rmt_mode = RMT_MODE_TX;
        c.channel = RMT_CHANNEL_0;
        c.gpio_num = GPIO_NUM_7;
        c.clk_div = 2;
        c.mem_block_num = 1;
        c.tx_config.loop_en = false;
        c.tx_config.carrier_en = false;
        c.tx_config.idle_output_en = true;
        c.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
        if (rmt_config(&c) != ESP_OK || rmt_driver_install(RMT_CHANNEL_0, 0, 0) != ESP_OK) {
            vTaskDelete(nullptr);
            return;
        }
        ready_.store(true);
        RgbJob job;
        bool busy = false, aborting = false;
        std::uint32_t last = 0;
        for (;;) {
            if (!busy && xQueueReceive(jobs_, &job, 0) == pdTRUE) {
                RgbReply r;
                r.id = job.id;
                r.lease = job.lease;
                if (!job.id || job.id <= last || job.lease.kind != Resource::Rgb ||
                    !job.lease.epoch || !job.lease.token ||
                    !encodePulses(job.bytes, sizeof(job.bytes), job.timing, pulses_, kSymbols) ||
                    rmt_wait_tx_done(RMT_CHANNEL_0, 0) != ESP_OK) {
                    r.quiescent = rmt_wait_tx_done(RMT_CHANNEL_0, 0) == ESP_OK;
                    r.completedAt = millis();
                    xQueueSend(replies_, &r, portMAX_DELAY);
                } else {
                    last = job.id;
                    for (unsigned i = 0; i < kFrameBytes * 8; ++i) {
                        items_[i].val = 0;
                        items_[i].level0 = 1;
                        items_[i].duration0 = pulses_[i].high;
                        items_[i].duration1 = pulses_[i].low;
                    }
                    // A zero first duration is an RMT terminator, not a LOW pulse.
                    items_[kSymbols - 1].val = 0;
                    items_[kSymbols - 1].duration0 = 12000;
                    items_[kSymbols - 1].duration1 = 1;
                    // Legacy IDF takes an internal semaphore even with false;
                    // only this worker calls it and only after terminal polling.
                    if (rmt_write_items(RMT_CHANNEL_0, items_, kSymbols, false) == ESP_OK) {
                        busy = true;
                        aborting = false;
                    } else {
                        r.quiescent = rmt_wait_tx_done(RMT_CHANNEL_0, 0) == ESP_OK;
                        r.completedAt = millis();
                        xQueueSend(replies_, &r, portMAX_DELAY);
                    }
                }
            }
            if (busy) {
                if (abortId_.load() == job.id && !aborting) {
                    rmt_tx_stop(RMT_CHANNEL_0);
                    aborting = true;
                }
                if (rmt_wait_tx_done(RMT_CHANNEL_0, 0) == ESP_OK) {
                    RgbReply r;
                    r.id = job.id;
                    r.lease = job.lease;
                    r.success = !aborting;
                    r.quiescent = true;
                    r.completedAt = millis();
                    xQueueSend(replies_, &r, portMAX_DELAY);
                    busy = false;
                }
                // If abort cannot prove quiescence, retain items_ indefinitely.
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    QueueHandle_t jobs_ = nullptr, replies_ = nullptr;
    std::atomic<bool> ready_{false};
    std::atomic<std::uint32_t> abortId_{0};
    bool attempted_ = false, started_ = false;
    Pulse pulses_[kSymbols];
    rmt_item32_t items_[kSymbols]; // Global/static object: internal BSS, not PSRAM.
};
GpioTransport &productionGpio() {
    static EspGpio value;
    return value;
}
RmtTransport &productionRmt() {
    static EspRmt value;
    return value;
}
I2cTransport &productionI2c() {
    static EspI2c value;
    return value;
}
Board compiledBoard() {
#if defined(SMART_HOME_TARGET_NANO)
    return Board::NanoM;
#else
    return Board::Unknown;
#endif
}
} // namespace hardware
