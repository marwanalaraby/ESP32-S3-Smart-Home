#include "civil_time.h"
#include <cstdlib>
#include <ctime>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <cwchar>
#ifdef _MSC_VER
#pragma comment(lib, "Advapi32.lib")
#endif
namespace {
DYNAMIC_TIME_ZONE_INFORMATION zone = {};
constexpr std::uint64_t kEpochTicks = 116444736000000000ULL;
bool systemUtc(std::int64_t utc, SYSTEMTIME& out) {
    const std::uint64_t ticks = kEpochTicks + static_cast<std::uint64_t>(utc)*10000000ULL;
    FILETIME file = {static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)};
    return FileTimeToSystemTime(&file, &out) != 0;
}
std::int64_t epoch(const SYSTEMTIME& value) {
    FILETIME file = {};
    if (!SystemTimeToFileTime(&value, &file)) return 0;
    const auto ticks = (static_cast<std::uint64_t>(file.dwHighDateTime)<<32) | file.dwLowDateTime;
    return static_cast<std::int64_t>((ticks-kEpochTicks)/10000000ULL);
}
}
#endif

namespace services {
std::uint32_t LocalTime::dateKey() const {
    return static_cast<std::uint32_t>(year*10000 + month*100 + day);
}
bool BerlinCalendar::begin() {
#ifdef _WIN32
    for (DWORD i=0; ; ++i) {
        const DWORD result = EnumDynamicTimeZoneInformation(i, &zone);
        if (result != ERROR_SUCCESS) return false;
        if (std::wcscmp(zone.TimeZoneKeyName, L"W. Europe Standard Time") == 0) break;
    }
#else
    // Newlib's supported POSIX timezone engine, not a bespoke DST algorithm.
    if (setenv("TZ", "CET-1CEST,M3.5.0/2,M10.5.0/3", 1) != 0) return false;
    tzset();
#endif
    initialized_ = true;
    return true;
}
bool BerlinCalendar::local(std::int64_t utc, LocalTime& out) const {
    if (!initialized_ || utc < kFirstUtc || utc >= kLastUtc) return false;
#ifdef _WIN32
    SYSTEMTIME input = {}, result = {};
    if (!systemUtc(utc, input) || !SystemTimeToTzSpecificLocalTimeEx(&zone, &input, &result)) return false;
    out = {result.wYear,result.wMonth,result.wDay,result.wHour,result.wMinute,result.wSecond,(result.wDayOfWeek+6)%7};
#else
    const time_t value = static_cast<time_t>(utc);
    tm result = {};
    if (!localtime_r(&value, &result)) return false;
    out = {result.tm_year+1900,result.tm_mon+1,result.tm_mday,result.tm_hour,result.tm_min,result.tm_sec,(result.tm_wday+6)%7};
#endif
    return true;
}
bool BerlinCalendar::occurrence(const LocalTime& date, int hour, int minute, std::int64_t& utc) const {
    if (!initialized_ || date.year < 2024 || date.year > 2037 || date.month < 1 || date.month > 12 ||
        date.day < 1 || date.day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    std::int64_t candidates[3] = {};
#ifdef _WIN32
    SYSTEMTIME input = {}, result = {};
    input.wYear=static_cast<WORD>(date.year); input.wMonth=static_cast<WORD>(date.month);
    input.wDay=static_cast<WORD>(date.day); input.wHour=static_cast<WORD>(hour); input.wMinute=static_cast<WORD>(minute);
    if (!TzSpecificLocalTimeToSystemTimeEx(&zone, &input, &result)) return false;
    candidates[1] = epoch(result); candidates[0]=candidates[1]-3600; candidates[2]=candidates[1]+3600;
#else
    for (int dst=0; dst<3; ++dst) {
        tm input = {};
        input.tm_year=date.year-1900; input.tm_mon=date.month-1; input.tm_mday=date.day;
        input.tm_hour=hour; input.tm_min=minute; input.tm_isdst=dst-1;
        candidates[dst]=static_cast<std::int64_t>(mktime(&input));
    }
#endif
    bool found=false;
    for (const auto candidate : candidates) {
        LocalTime verified = {};
        if (local(candidate,verified) && verified.year==date.year && verified.month==date.month && verified.day==date.day &&
            verified.hour==hour && verified.minute==minute && verified.second==0 && (!found || candidate<utc)) {
            utc=candidate; found=true;
        }
    }
    return found;
}
bool BerlinCalendar::next(std::int64_t after, int hour, int minute, unsigned weekdays, std::int64_t& utc) const {
    if (!weekdays || weekdays>127) return false;
    LocalTime first={}; std::int64_t noon=0;
    if (!local(after,first) || !occurrence(first,12,0,noon)) return false;
    bool found=false;
    // Probe dates from local noon. Adding 24h to a late-night timestamp can
    // skip the next local date at the spring transition (23:59 -> 00:59).
    // Noon stays on the intended date across Berlin's one-hour transitions.
    for (int day=0; day<9; ++day) {
        LocalTime date = {};
        std::int64_t candidate=0;
        if (local(noon+static_cast<std::int64_t>(day)*86400,date) &&
            (weekdays & (1U<<date.weekday)) && occurrence(date,hour,minute,candidate) &&
            candidate>after && (!found || candidate<utc)) { utc=candidate; found=true; }
    }
    return found;
}
void TrustedClock::begin() { *this=TrustedClock(); }
void TrustedClock::network(bool connected, std::uint32_t revision) {
    if (!connected || revision != revision_) {
        if (status_.trusted) ++status_.generation;
        status_.trusted=false; status_.utc=0; status_.reason=connected ? "awaiting_sync" : "network_unavailable";
    }
    status_.connected=connected; revision_=revision;
}
bool TrustedClock::synchronize(std::uint64_t now, std::int64_t utc, std::uint32_t revision, unsigned fractionalMs) {
    if (!status_.connected || revision!=revision_ || utc<kFirstUtc || utc>=kLastUtc || now<synchronizedMs_ || fractionalMs>999) return false;
    const auto previous=read(now);
    const auto difference=utc-previous.utc;
    if (!previous.trusted || difference>2 || difference< -2) ++status_.generation;
    synchronizedMs_=now; synchronizedUtc_=utc; fractionalMs_=fractionalMs;
    status_.trusted=true; status_.lastSyncUtc=utc; status_.utc=utc; status_.reason="synchronized";
    return true;
}
ClockStatus TrustedClock::read(std::uint64_t now) {
    if (status_.trusted) {
        if (now<synchronizedMs_ || now-synchronizedMs_>=kTrustMs) {
            status_.trusted=false; status_.utc=0; status_.reason="synchronization_expired"; ++status_.generation;
        } else {
            status_.utc=synchronizedUtc_+static_cast<std::int64_t>((now-synchronizedMs_+fractionalMs_)/1000);
            if (status_.utc>=kLastUtc) { status_.trusted=false; status_.utc=0; status_.reason="unsupported_date"; ++status_.generation; }
        }
    }
    return status_;
}
}  // namespace services
