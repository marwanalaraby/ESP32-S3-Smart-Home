#pragma once
#include "service_core.h"
#include "service_json.h"
#include "request_queue.h"
#include "../hardware/storage_handoff.h"
#include <atomic>
#include <sys/time.h>
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

namespace services {
struct SyncSample { std::int64_t utc; std::uint64_t monotonicMs; std::uint32_t epoch; unsigned fractionalMs; };
struct StorageJob { SaveJob save; hardware::Lease lease; };
struct IoReply { hardware::Lease lease; bool boot,success; LoadResult load; std::uint32_t token; Configuration configuration; };
class Services {
public:
    void attachArbiter(hardware::ResourceArbiter* a) { arbiter_=a; }
    bool begin();
    void network(bool up,std::uint32_t epoch);
    void update(std::uint32_t nowMs,std::uint64_t monotonicMs,bool motorActive);
    void publish(std::uint32_t nowMs,std::uint64_t monotonicMs);
    bool enqueue(const Mutation&,std::uint32_t epoch,std::uint32_t nowMs,std::uint32_t& id);
    std::size_t copyStatus(char* out,std::size_t capacity,std::uint32_t nowMs,std::uint32_t epoch);
    void cancelCurtains() { core_.cancelCurtains(); }
    void readiness(const m2::CoreStatus& lighting,const m6::Status& curtains);
    ServiceCore& control() { return core_; }  // Loop owner only.
private:
    static void workerEntry(void*);
    static void synchronized(::timeval*);
    void worker();
    hardware::ResourceArbiter* arbiter_=nullptr;
    hardware::StorageHandoff handoff_;
    hardware::Lease bootLease_;
    bool beginAttempted_=false,bootAcknowledged_=false;
    ServiceCore core_;
    Journal journal_;  // I/O worker only; fixed workspace stays off task stacks.
    ServiceEncoder encoder_; // Loop-owned, bounded snapshot encoder.
    SemaphoreHandle_t mutex_=nullptr;
    QueueHandle_t jobs_=nullptr,replies_=nullptr,sync_=nullptr;
    RequestQueue requests_;
    std::atomic<bool> linkUp_{false};
    std::atomic<std::uint32_t> epoch_{0};
    std::atomic<std::uint32_t> sntpEpoch_{0},syncCount_{0};
    bool lightingReady_=false,curtainsReady_=false;
    char published_[8192]={},work_[8192]={};
    std::size_t publishedSize_=0;
    std::uint32_t publishedAt_=0,publishedEpoch_=0;
    bool started_=false;
    static Services* active_;
};
}  // namespace services
