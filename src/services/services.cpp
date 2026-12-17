#include "services.h"
#include "time/sync_retry.h"
#include "nvs_startup_policy.h"
#include <nvs.h>
#include <esp_sntp.h>
#include <esp_timer.h>
#include <sys/time.h>
#include <cstring>

namespace {
class NvsStore : public services::RecordStore {
public:
    bool begin() {
        return startup_storage::observedInitializationResult()==ESP_OK &&
            nvs_open("smart-home-v1",NVS_READWRITE,&handle_)==ESP_OK;
    }
    services::ReadResult read(unsigned slot,char* out,std::size_t capacity,std::size_t& size) override {
        if (slot>1) return services::ReadResult::Failed;
        size=capacity;
        const auto result=nvs_get_blob(handle_,slot?"record-b":"record-a",out,&size);
        return result==ESP_OK?services::ReadResult::Found:result==ESP_ERR_NVS_NOT_FOUND?services::ReadResult::Missing:services::ReadResult::Failed;
    }
    bool write(unsigned slot,const char* data,std::size_t size) override {
        return slot<=1 && nvs_set_blob(handle_,slot?"record-b":"record-a",data,size)==ESP_OK && nvs_commit(handle_)==ESP_OK;
    }
private:
    nvs_handle_t handle_=0;
};
const char* loadName(services::LoadResult r) {
    return r==services::LoadResult::Loaded?"ready":r==services::LoadResult::Empty?"empty":
        r==services::LoadResult::Corrupt?"corrupt":r==services::LoadResult::Unsupported?"unsupported_schema":"read_failed";
}

}
namespace services {
Services* Services::active_=nullptr;
bool Services::begin() {
    if (beginAttempted_) return false;
    beginAttempted_=true;
    if (!core_.begin() || !arbiter_ || arbiter_->state()!=hardware::Resource::Boot || !arbiter_->lease().epoch) return false;
    bootLease_=arbiter_->lease();
    mutex_=xSemaphoreCreateMutex(); jobs_=xQueueCreate(1,sizeof(StorageJob));
    replies_=xQueueCreate(1,sizeof(IoReply)); sync_=xQueueCreate(1,sizeof(SyncSample));
    if (!mutex_ || !jobs_ || !replies_ || !sync_) {
        core_.loaded(defaultConfiguration(),LoadResult::ReadFailed); return false;
    }
    active_=this;
    started_=xTaskCreatePinnedToCore(workerEntry,"smart-home-store",12288,this,1,nullptr,0)==pdPASS;
    if (!started_) core_.loaded(defaultConfiguration(),LoadResult::ReadFailed);
    return started_;
}
void Services::network(bool up,std::uint32_t epoch) {
    epoch_.store(epoch); linkUp_.store(up); core_.network(up,epoch);
}
void Services::synchronized(::timeval* value) {
    auto* owner=active_;
    if (!owner || !value || !owner->linkUp_.load() || owner->sntpEpoch_.load()!=owner->epoch_.load() ||
        value->tv_sec<kFirstUtc || value->tv_sec>=kLastUtc || value->tv_usec<0 || value->tv_usec>=1000000) return;
    const auto now=static_cast<std::uint64_t>(esp_timer_get_time())/1000U;
    const auto fraction=static_cast<std::uint64_t>(value->tv_usec)/1000U;
    const SyncSample sample={value->tv_sec,now,owner->epoch_.load(),static_cast<unsigned>(fraction)};
    xQueueOverwrite(owner->sync_,&sample);  // Callback only transfers evidence.
    owner->syncCount_.fetch_add(1);
}
void Services::workerEntry(void* context) { static_cast<Services*>(context)->worker(); }
void Services::worker() {
    NvsStore store;
    IoReply reply={}; reply.boot=true;reply.lease=bootLease_;
    reply.load=store.begin()?journal_.load(store,reply.configuration):LoadResult::ReadFailed;
    reply.success=reply.load==LoadResult::Loaded || reply.load==LoadResult::Empty;
    xQueueOverwrite(replies_,&reply);
    SyncRetry retry;
    StorageJob work={};
    std::uint32_t lastLease=0;
    for (;;) {
        const auto now=static_cast<std::uint64_t>(esp_timer_get_time())/1000U;
        const auto epoch=epoch_.load(); const bool connected=linkUp_.load();
        const auto action=retry.update(now,connected,epoch,syncCount_.load());
        if (action==SyncAction::Stop) {
            sntpEpoch_.store(0);
            esp_sntp_stop();
        }
        if (action==SyncAction::Start) {
            esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
            esp_sntp_setservername(0,const_cast<char*>("pool.ntp.org"));
            esp_sntp_setservername(1,const_cast<char*>("time.cloudflare.com"));
            esp_sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
            esp_sntp_set_time_sync_notification_cb(synchronized);
            esp_sntp_set_sync_interval(15U*60U*1000U);
            sntpEpoch_.store(epoch);
            esp_sntp_init();
        }
        if (xQueueReceive(jobs_,&work,0)==pdTRUE) {
            reply={};reply.boot=false;reply.token=work.save.token;reply.lease=work.lease;
            // Only immutable owner grants enter this queue. Never grant from worker.
            if(work.lease.kind==hardware::Resource::Flash && work.lease.epoch==bootLease_.epoch && work.lease.token>lastLease) {
                lastLease=work.lease.token;
                reply.success=journal_.save(store,work.save.configuration);
            }
            // journal.save includes commit and readback. Its return is terminal.
            xQueueSend(replies_,&reply,portMAX_DELAY);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
void Services::readiness(const m2::CoreStatus& lighting,const m6::Status& curtains) {
    lightingReady_=lighting.initialized && lighting.mode==m2::Mode::Automatic;
    curtainsReady_=curtains.initialized && curtains.mode==m6::Mode::Automatic && curtains.driverAvailable &&
        curtains.fault==m6::Fault::None && !curtains.stopHold && curtains.limits.available && curtains.limits.valid &&
        curtains.limits.fresh && curtains.limits.debounced &&
        (curtains.position==m6::Endpoint::Open || curtains.position==m6::Endpoint::Closed);
}
bool Services::enqueue(const Mutation& mutation,std::uint32_t epoch,std::uint32_t nowMs,std::uint32_t& id) {
    id=0;
    if (!started_ || !mutex_ || xSemaphoreTake(mutex_,0)!=pdTRUE) return false;
    const bool ready=requests_.enqueue(mutation,epoch,epoch_.load(),linkUp_.load(),nowMs,id);
    xSemaphoreGive(mutex_); return ready;
}
void Services::update(std::uint32_t nowMs,std::uint64_t monotonicMs,bool motorActive) {
    if (!started_) return;
    IoReply reply={};
    if (xQueueReceive(replies_,&reply,0)==pdTRUE) {
        if (reply.boot) {
            // Boot provenance is captured before task creation; workers cannot grant it.
            if (!bootAcknowledged_ && reply.lease==bootLease_) {
                bootAcknowledged_=true;
                if(arbiter_->bootComplete(reply.lease.epoch,true)) core_.loaded(reply.configuration,reply.load);
                else core_.loaded(defaultConfiguration(),LoadResult::ReadFailed);
                Serial.printf("[storage] %s\n",loadName(reply.load));
            }
        } else if(handoff_.acknowledge(reply.token,reply.lease,true)) core_.saved(reply.token,reply.success,monotonicMs);
    }
    SyncSample sample={};
    if (xQueueReceive(sync_,&sample,0)==pdTRUE) core_.synchronize(sample.monotonicMs,sample.utc,sample.epoch,sample.fractionalMs);
    ServiceRequest request={}; bool have=false;
    if (xSemaphoreTake(mutex_,0)==pdTRUE) {
        have=requests_.take(request);
        xSemaphoreGive(mutex_);
    }
    if (have) {
        const char* reason=request.rejection(nowMs,epoch_.load(),linkUp_.load());
        if (reason) core_.rejectRequest(request.id,request.epoch,reason);
        else core_.request(request.mutation,request.id,request.epoch,monotonicMs);
    }
    core_.poll(monotonicMs);
    if(arbiter_->state()==hardware::Resource::Quarantined && handoff_.active())
        core_.saved(handoff_.job(),false,monotonicMs);
    if (!motorActive && arbiter_->state()==hardware::Resource::Idle) {
        StorageJob work={};
        if(core_.takeSave(work.save,monotonicMs)) {
            if(!handoff_.reserve(*arbiter_,work.save.token,nowMs))core_.retrySave();
            else {
                work.lease=handoff_.lease();
                if(xQueueSend(jobs_,&work,0)!=pdTRUE){handoff_.enqueueFailed();core_.retrySave();}
            }
        }
    }
}
std::size_t Services::copyStatus(char* out,std::size_t capacity,std::uint32_t nowMs,std::uint32_t epoch) {
    if (!mutex_ || xSemaphoreTake(mutex_,0)!=pdTRUE) return 0;
    const auto size=publishedSize_;
    const bool valid=publishedEpoch_==epoch && static_cast<std::uint32_t>(nowMs-publishedAt_)<1500 && size && size<capacity;
    if (valid) { std::memcpy(out,published_,size); out[size]='\0'; }
    xSemaphoreGive(mutex_); return valid?size:0;
}
void Services::publish(std::uint32_t nowMs,std::uint64_t monotonicMs) {
    const auto epoch=epoch_.load();
    const auto size=encoder_.encode(core_,monotonicMs,epoch,lightingReady_,curtainsReady_,work_,sizeof(work_));
    if (!size) return;
    if (!mutex_ || xSemaphoreTake(mutex_,0)!=pdTRUE) return;
    if (epoch==epoch_.load()) {
        std::memcpy(published_,work_,size); publishedSize_=size; publishedAt_=nowMs; publishedEpoch_=epoch;
    }
    xSemaphoreGive(mutex_);
}
}  // namespace services
