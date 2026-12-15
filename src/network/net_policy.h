#pragma once

#include <cstddef>
#include <cstdint>

namespace netpolicy {
struct StringView { const char* data; std::size_t size; };

enum class WifiAction { None, BeginStation, DisconnectAttempt };
enum class WifiState { MissingCredentials, Disconnected, Connecting, Connected, Backoff };
struct WifiStatus {
    WifiState state;
    bool connected;
    bool disconnectedEvent;
    std::uint32_t epoch;
    std::uint32_t retryDelayMs;
    std::uint32_t attemptCount;
};

class WifiPlanner {
public:
    WifiPlanner();
    void begin(std::uint32_t nowMs, bool credentialsConfigured);
    WifiAction tick(std::uint32_t nowMs, bool linkUp);
    const WifiStatus& status() const;
    static constexpr std::uint32_t kConnectionTimeoutMs = 15000;
    static constexpr std::uint32_t kMinRetryMs = 1000;
    static constexpr std::uint32_t kMaxRetryMs = 30000;
private:
    void backoff(std::uint32_t nowMs);
    WifiStatus status_;
    bool configured_;
    std::uint32_t sinceMs_;
    std::uint32_t nextRetryMs_;
};

enum class AuthResult { Ok, NotConfigured, Disconnected, Unauthorized,
    SessionInvalid, Expired, OriginDenied, TooLarge, RateLimited, InvalidRequest };

struct RequestMeta {
    StringView method;          // Exact GET or POST.
    StringView host;
    StringView origin;
    StringView bearer;          // Token only, after strict Authorization parsing.
    StringView session;         // X-Session value, required for POST only.
    StringView expectedIPv4;    // Trusted current device address, not client input.
    std::size_t bodyBytes;
    std::size_t headerBytes;
    bool isStop;                // Trusted parsed M6 STOP classification, never a payload flag.
    bool originPresent;        // An explicitly empty Origin must not count as absent.
};

class SecurityPolicy {
public:
    SecurityPolicy();
    bool configure(StringView bearerToken);
    void connectionChanged(std::uint32_t epoch, bool connected);
    bool installSession(std::uint32_t nowMs, std::uint32_t epoch, StringView nonce);
    bool sessionValid(std::uint32_t nowMs);
    bool configured() const;
    // Header preflight: all request/auth checks, without spending rate allowance.
    AuthResult checkRequest(std::uint32_t nowMs, const RequestMeta& request);
    AuthResult authorize(std::uint32_t nowMs, const RequestMeta& request);

    static constexpr std::size_t kMaxHeaderBytes = 1400;
    static constexpr std::size_t kMaxBodyBytes = 256;
    static constexpr std::size_t kMinTokenBytes = 32;
    static constexpr std::size_t kMaxTokenBytes = 64;
    static constexpr std::size_t kSessionBytes = 32;
    static constexpr std::uint32_t kSessionLifetimeMs = 8U * 60U * 60U * 1000U;
    static constexpr unsigned kRequestsPerSecond = 12;

private:
    void invalidateSession();
    bool configured_;
    bool connected_;
    bool sessionActive_;
    bool sessionExpired_;
    bool haveRateWindow_;
    char token_[kMaxTokenBytes];
    char nonce_[kSessionBytes];
    std::size_t tokenSize_;
    std::uint32_t epoch_;
    std::uint32_t installedMs_;
    std::uint32_t rateWindowMs_;
    unsigned rateCount_;
};
}  // namespace netpolicy
