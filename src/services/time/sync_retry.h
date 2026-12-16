#pragma once
#include <cstdint>

namespace services {
enum class SyncAction { None, Start, Stop };

// Worker-owned lifecycle only. Callback evidence is a monotonic counter;
// trusted clock acceptance remains independently bound to the network epoch.
class SyncRetry {
public:
    SyncAction update(std::uint64_t now, bool connected, std::uint32_t epoch, std::uint32_t syncCount) {
        if (epoch != epoch_ || connected != connected_) {
            epoch_=epoch; connected_=connected; seenSync_=syncCount;
            nextAttempt_=now; retryMs_=1000; everSynced_=false;
            if (running_) { running_=false; return SyncAction::Stop; }
        }
        if (!connected) return SyncAction::None;
        if (!running_) {
            if (now < nextAttempt_) return SyncAction::None;
            running_=true; attemptAt_=now; seenSync_=syncCount;
            return SyncAction::Start;
        }
        if (seenSync_ != syncCount) {
            seenSync_=syncCount; everSynced_=true; attemptAt_=now; retryMs_=1000;
        }
        const auto limit=everSynced_ ? 20ULL*60*1000 : 30000ULL;
        if (now < attemptAt_ || now-attemptAt_ >= limit) {
            running_=false; everSynced_=false; nextAttempt_=now+retryMs_;
            retryMs_=retryMs_>=30000 ? 60000 : retryMs_*2;
            return SyncAction::Stop;
        }
        return SyncAction::None;
    }
private:
    std::uint64_t attemptAt_=0, nextAttempt_=0;
    std::uint32_t epoch_=0, seenSync_=0, retryMs_=1000;
    bool connected_=false, running_=false, everSynced_=false;
};
} // namespace services
