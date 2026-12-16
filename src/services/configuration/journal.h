#pragma once
#include "configuration.h"
#include <ArduinoJson.h>

namespace services {
constexpr std::size_t kRecordBytes=8192;
enum class ReadResult { Found, Missing, Failed };
class RecordStore {
public:
    virtual ~RecordStore() = default;
    virtual ReadResult read(unsigned slot, char* output, std::size_t capacity, std::size_t& size)=0;
    virtual bool write(unsigned slot, const char* data, std::size_t size)=0;
};
enum class LoadResult { Loaded, Empty, Corrupt, Unsupported, ReadFailed };
// Used ONLY by the storage I/O owner, not the control loop or HTTP task.
class Journal {
public:
    LoadResult load(RecordStore&, Configuration&);
    bool save(RecordStore&, const Configuration&);
    std::uint32_t generation() const { return generation_; }
private:
    bool decode(const char*,std::size_t,Configuration&,std::uint32_t&,bool& unsupported);
    std::size_t encode(const Configuration&,std::uint32_t);
    StaticJsonDocument<16384> document_;
    char record_[kRecordBytes]={};
    char verified_[kRecordBytes]={};
    std::uint32_t generation_=0;
    unsigned activeSlot_=1;
};
}  // namespace services
