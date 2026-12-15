#include "net_policy.h"

namespace {
bool usable(netpolicy::StringView view) { return view.size == 0 || view.data != nullptr; }
bool equal(netpolicy::StringView view, const char* text, std::size_t size) {
    if (!usable(view) || view.size != size) return false;
    for (std::size_t i = 0; i < size; ++i) if (view.data[i] != text[i]) return false;
    return true;
}
char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }
bool prefix(netpolicy::StringView view, const char* text, std::size_t size) {
    if (view.size < size) return false;
    for (std::size_t i = 0; i < size; ++i) if (lower(view.data[i]) != text[i]) return false;
    return true;
}
bool tokenValid(netpolicy::StringView view) {
    if (!usable(view) || view.size < 32 || view.size > 64) return false;
    bool uniform = true;
    for (std::size_t i = 0; i < view.size; ++i) {
        const char c = view.data[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
        if (c != view.data[0]) uniform = false;
    }
    if (uniform || prefix(view, "replace", 7) || prefix(view, "placeholder", 11)) return false;
    return !equal(view, "0123456789abcdef0123456789abcdef", 32) &&
           !equal(view, "abcdefghijklmnopqrstuvwxyz012345", 32);
}
bool nonceValid(netpolicy::StringView nonce) {
    if (!usable(nonce) || nonce.size != 32) return false;
    for (std::size_t i = 0; i < nonce.size; ++i) {
        const char c = nonce.data[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}
// Compare all padded positions. Work does not stop at the first differing byte.
// This is a fixed-work C++ comparison, not a claim about every compiler/CPU's timing.
bool fixedEqual(const char* expected, std::size_t expectedSize,
                netpolicy::StringView supplied, std::size_t window) {
    volatile unsigned difference = supplied.size == expectedSize ? 0U : 1U;
    for (std::size_t i = 0; i < window; ++i) {
        const unsigned actual = i < supplied.size ? static_cast<unsigned char>(supplied.data[i]) : 0U;
        difference |= static_cast<unsigned char>(expected[i]) ^ actual;
    }
    return difference == 0;
}
bool ipv4(netpolicy::StringView address) {
    if (!usable(address) || address.size < 7 || address.size > 15) return false;
    std::size_t at = 0;
    bool anyNonzero = false;
    bool all255 = true;
    for (unsigned part = 0; part < 4; ++part) {
        const std::size_t start = at;
        unsigned value = 0;
        while (at < address.size && address.data[at] >= '0' && address.data[at] <= '9') {
            value = value * 10U + static_cast<unsigned>(address.data[at] - '0');
            ++at;
            if (at - start > 3 || value > 255) return false;
        }
        if (at == start || (at - start > 1 && address.data[start] == '0')) return false;
        anyNonzero = anyNonzero || value != 0;
        all255 = all255 && value == 255;
        if (part != 3 && (at >= address.size || address.data[at++] != '.')) return false;
    }
    return at == address.size && anyNonzero && !all255;
}
bool hostAllowed(netpolicy::StringView host, netpolicy::StringView expected) {
    if (!ipv4(expected) || !usable(host)) return false;
    if (host.size != expected.size && host.size != expected.size + 3) return false;
    for (std::size_t i = 0; i < expected.size; ++i) if (host.data[i] != expected.data[i]) return false;
    return host.size == expected.size ||
        (host.data[expected.size] == ':' && host.data[expected.size + 1] == '8' &&
         host.data[expected.size + 2] == '0');
}
bool originAllowed(const netpolicy::RequestMeta& request) {
    if (!hostAllowed(request.host, request.expectedIPv4) || !usable(request.origin)) return false;
    if (!request.originPresent && request.origin.size == 0) return true;
    if (request.origin.size != request.host.size + 7) return false;
    const netpolicy::StringView scheme = {request.origin.data, 7};
    if (!equal(scheme, "http://", 7)) return false;
    for (std::size_t i = 0; i < request.host.size; ++i)
        if (request.origin.data[i + 7] != request.host.data[i]) return false;
    return true;
}
}  // namespace

namespace netpolicy {
constexpr std::uint32_t WifiPlanner::kConnectionTimeoutMs;
constexpr std::uint32_t WifiPlanner::kMinRetryMs;
constexpr std::uint32_t WifiPlanner::kMaxRetryMs;
constexpr std::size_t SecurityPolicy::kMaxHeaderBytes;
constexpr std::size_t SecurityPolicy::kMaxBodyBytes;
constexpr std::size_t SecurityPolicy::kMinTokenBytes;
constexpr std::size_t SecurityPolicy::kMaxTokenBytes;
constexpr std::size_t SecurityPolicy::kSessionBytes;
constexpr std::uint32_t SecurityPolicy::kSessionLifetimeMs;
constexpr unsigned SecurityPolicy::kRequestsPerSecond;

WifiPlanner::WifiPlanner()
    : status_{WifiState::MissingCredentials, false, false, 0, kMinRetryMs, 0},
      configured_(false), sinceMs_(0), nextRetryMs_(kMinRetryMs) {}
void WifiPlanner::begin(std::uint32_t nowMs, bool credentialsConfigured) {
    *this = WifiPlanner();
    configured_ = credentialsConfigured;
    sinceMs_ = nowMs;
    status_.state = configured_ ? WifiState::Disconnected : WifiState::MissingCredentials;
}
void WifiPlanner::backoff(std::uint32_t nowMs) {
    status_.state = WifiState::Backoff;
    status_.retryDelayMs = nextRetryMs_;
    nextRetryMs_ = nextRetryMs_ >= kMaxRetryMs / 2 ? kMaxRetryMs : nextRetryMs_ * 2U;
    sinceMs_ = nowMs;
}
WifiAction WifiPlanner::tick(std::uint32_t nowMs, bool linkUp) {
    status_.disconnectedEvent = false;
    if (!configured_) return WifiAction::None;
    if (linkUp) {
        if (!status_.connected) ++status_.epoch;
        status_.connected = true;
        status_.state = WifiState::Connected;
        status_.retryDelayMs = nextRetryMs_ = kMinRetryMs;
        return WifiAction::None;
    }
    if (status_.connected) {
        status_.connected = false;
        ++status_.epoch;
        status_.disconnectedEvent = true;
        backoff(nowMs);
        return WifiAction::None;
    }
    if (status_.state == WifiState::Connecting) {
        if (static_cast<std::uint32_t>(nowMs - sinceMs_) < kConnectionTimeoutMs)
            return WifiAction::None;
        backoff(nowMs);
        return WifiAction::DisconnectAttempt;
    }
    if (status_.state == WifiState::Backoff &&
        static_cast<std::uint32_t>(nowMs - sinceMs_) < status_.retryDelayMs)
        return WifiAction::None;
    status_.state = WifiState::Connecting;
    sinceMs_ = nowMs;
    if (status_.attemptCount != UINT32_MAX) ++status_.attemptCount;
    return WifiAction::BeginStation;
}
const WifiStatus& WifiPlanner::status() const { return status_; }

SecurityPolicy::SecurityPolicy()
    : configured_(false), connected_(false), sessionActive_(false), sessionExpired_(false),
      haveRateWindow_(false), token_{}, nonce_{}, tokenSize_(0), epoch_(0),
      installedMs_(0), rateWindowMs_(0), rateCount_(0) {}
void SecurityPolicy::invalidateSession() {
    sessionActive_ = false;
    sessionExpired_ = false;
    for (std::size_t i = 0; i < kSessionBytes; ++i) nonce_[i] = 0;
}
bool SecurityPolicy::configure(StringView bearerToken) {
    invalidateSession();
    configured_ = false;
    tokenSize_ = 0;
    for (std::size_t i = 0; i < kMaxTokenBytes; ++i) token_[i] = 0;
    haveRateWindow_ = false;
    rateCount_ = 0;
    if (!tokenValid(bearerToken)) return false;
    tokenSize_ = bearerToken.size;
    for (std::size_t i = 0; i < tokenSize_; ++i) token_[i] = bearerToken.data[i];
    configured_ = true;
    return true;
}
void SecurityPolicy::connectionChanged(std::uint32_t epoch, bool connected) {
    if (!connected || epoch != epoch_) {
        invalidateSession();
        haveRateWindow_ = false;
        rateCount_ = 0;
    }
    epoch_ = epoch;
    connected_ = connected;
}
bool SecurityPolicy::installSession(std::uint32_t nowMs, std::uint32_t epoch, StringView nonce) {
    invalidateSession();
    if (!configured_ || !connected_ || epoch != epoch_ || !nonceValid(nonce)) return false;
    for (std::size_t i = 0; i < kSessionBytes; ++i) nonce_[i] = nonce.data[i];
    installedMs_ = nowMs;
    sessionActive_ = true;
    return true;
}
bool SecurityPolicy::sessionValid(std::uint32_t nowMs) {
    if (sessionActive_ && static_cast<std::uint32_t>(nowMs - installedMs_) >= kSessionLifetimeMs) {
        sessionActive_ = false;
        sessionExpired_ = true;
    }
    return configured_ && connected_ && sessionActive_;
}
bool SecurityPolicy::configured() const { return configured_; }
AuthResult SecurityPolicy::checkRequest(std::uint32_t nowMs, const RequestMeta& request) {
    if (!configured_) return AuthResult::NotConfigured;
    if (!connected_) return AuthResult::Disconnected;
    sessionValid(nowMs);  // Observe expiry even when the following request is rejected.
    if (request.headerBytes > kMaxHeaderBytes || request.bodyBytes > kMaxBodyBytes)
        return AuthResult::TooLarge;
    const bool get = equal(request.method, "GET", 3);
    const bool post = equal(request.method, "POST", 4);
    if ((!get && !post) || (get && request.bodyBytes != 0) ||
        (post && request.bodyBytes == 0) || (get && request.isStop) ||
        !usable(request.bearer) || !usable(request.session)) return AuthResult::InvalidRequest;
    if (!originAllowed(request)) return AuthResult::OriginDenied;
    if (!fixedEqual(token_, tokenSize_, request.bearer, kMaxTokenBytes)) return AuthResult::Unauthorized;
    if (post) {
        if (!sessionValid(nowMs)) return sessionExpired_ ? AuthResult::Expired : AuthResult::SessionInvalid;
        if (!fixedEqual(nonce_, kSessionBytes, request.session, kSessionBytes)) return AuthResult::SessionInvalid;
    }
    return AuthResult::Ok;
}
AuthResult SecurityPolicy::authorize(std::uint32_t nowMs, const RequestMeta& request) {
    const AuthResult checked = checkRequest(nowMs, request);
    if (checked != AuthResult::Ok) return checked;
    // STOP bypasses only the authorized-request bucket, never the checks above.
    if (request.isStop) return AuthResult::Ok;
    if (!haveRateWindow_ || static_cast<std::uint32_t>(nowMs - rateWindowMs_) >= 1000U) {
        haveRateWindow_ = true;
        rateWindowMs_ = nowMs;
        rateCount_ = 0;
    }
    if (rateCount_ >= kRequestsPerSecond) return AuthResult::RateLimited;
    ++rateCount_;
    return AuthResult::Ok;
}
}  // namespace netpolicy
