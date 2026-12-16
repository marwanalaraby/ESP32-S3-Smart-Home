#pragma once
#include "configuration/mutations.h"

namespace services {
struct ServiceRequest {
    Mutation mutation;
    std::uint32_t id,epoch,queuedMs;
    const char* rejection(std::uint32_t now,std::uint32_t currentEpoch,bool up) const {
        return epoch!=currentEpoch || !up ? "network_epoch_changed" :
            static_cast<std::uint32_t>(now-queuedMs)>=1000 ? "request_expired" : nullptr;
    }
};
// Transport owns synchronization. The controller loop consumes one request at
// a time; this queue cannot occupy or delay the separate priority STOP slot.
class RequestQueue {
public:
    bool enqueue(const Mutation& mutation,std::uint32_t epoch,std::uint32_t currentEpoch,
                 bool up,std::uint32_t now,std::uint32_t& id) {
        id=0;
        if (count_==2 || epoch!=currentEpoch || !up || nextId_==0xffffffffU) return false;
        id=++nextId_; requests_[count_++]={mutation,id,epoch,now}; return true;
    }
    bool take(ServiceRequest& out) {
        if (!count_) return false;
        out=requests_[0];
        for (std::size_t i=1;i<count_;++i) requests_[i-1]=requests_[i];
        --count_; return true;
    }
private:
    ServiceRequest requests_[2]={};
    std::size_t count_=0;
    std::uint32_t nextId_=0;
};
} // namespace services
