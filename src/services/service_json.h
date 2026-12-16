#pragma once
#include "service_core.h"

namespace services {
class ServiceEncoder {
public:
    std::size_t encode(ServiceCore& core,std::uint64_t monotonicMs,std::uint32_t epoch,
                       bool lightingReady,bool curtainsReady,char* output,std::size_t capacity);
private:
    StaticJsonDocument<16384> document_;
    std::int64_t nextUtc_[kMaxSchedules]={};
    std::size_t nextCursor_=0;
    std::uint32_t nextRevision_=0,nextClockGeneration_=0,sequence_=0;
    std::int64_t nextMinute_=0;
};
}  // namespace services
