#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../src/network/net_policy.h"

namespace {
// Deliberately recognizable test-only fixtures, never deployed credentials.
const char kToken[] = "TEST_only_NetPolicy_credential_1234567890";
const char kNonce[] = "0123456789abcdef0123456789abcdef";
const char kOtherNonce[] = "fedcba9876543210fedcba9876543210";

netpolicy::StringView view(const char* text) { return {text, std::strlen(text)}; }
bool check(bool value, const char* expression, int line) {
    if (!value) std::printf("  line %d: %s\n", line, expression);
    return value;
}
#define CHECK(expression) do { \
    if (!check((expression), #expression, __LINE__)) return false; \
} while (false)
std::uint32_t after(std::uint32_t start, std::uint32_t delta) {
    return static_cast<std::uint32_t>(start + delta);
}
netpolicy::RequestMeta getRequest() {
    return {view("GET"), view("192.168.1.50"), {nullptr, 0}, view(kToken),
            {nullptr, 0}, view("192.168.1.50"), 0, 200, false, false};
}
netpolicy::RequestMeta postRequest() {
    netpolicy::RequestMeta request = getRequest();
    request.method = view("POST"); request.bodyBytes = 2; request.session = view(kNonce);
    return request;
}
bool ready(netpolicy::SecurityPolicy& policy, std::uint32_t now = 0) {
    if (!policy.configure(view(kToken))) return false;
    policy.connectionChanged(1, true);
    return policy.installSession(now, 1, view(kNonce));
}

bool missingCredentialsNeverRequestWifiOperations() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, false);
    const std::uint32_t times[] = {0, 15000, 30000, 0x70000000U, 0xe0000000U, 0};
    for (std::uint32_t now : times) {
        CHECK(planner.tick(now, false) == netpolicy::WifiAction::None);
        CHECK(planner.tick(now, true) == netpolicy::WifiAction::None);
    }
    CHECK(planner.status().state == netpolicy::WifiState::MissingCredentials);
    CHECK(!planner.status().connected && planner.status().attemptCount == 0);
    return true;
}

bool configuredStartupStartsOneBoundedAttempt() {
    netpolicy::WifiPlanner planner;
    planner.begin(100, true);
    CHECK(planner.status().state == netpolicy::WifiState::Disconnected);
    CHECK(planner.tick(100, false) == netpolicy::WifiAction::BeginStation);
    CHECK(planner.status().state == netpolicy::WifiState::Connecting);
    CHECK(planner.status().attemptCount == 1);
    CHECK(planner.tick(100, false) == netpolicy::WifiAction::None);
    CHECK(planner.tick(15099, false) == netpolicy::WifiAction::None);
    CHECK(planner.tick(15100, false) == netpolicy::WifiAction::DisconnectAttempt);
    CHECK(planner.status().state == netpolicy::WifiState::Backoff);
    CHECK(planner.tick(15101, false) == netpolicy::WifiAction::None);
    return true;
}

bool backoffRetriesAtExactDeadlineWithoutBusyLoop() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, true);
    CHECK(planner.tick(0, false) == netpolicy::WifiAction::BeginStation);
    CHECK(planner.tick(15000, false) == netpolicy::WifiAction::DisconnectAttempt);
    CHECK(planner.status().retryDelayMs == 1000);
    CHECK(planner.tick(15999, false) == netpolicy::WifiAction::None);
    CHECK(planner.tick(16000, false) == netpolicy::WifiAction::BeginStation);
    CHECK(planner.status().attemptCount == 2);
    return true;
}

bool exponentialRetryIsCappedAndConnectionResetsDelay() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, true);
    std::uint32_t now = 0;
    CHECK(planner.tick(now, false) == netpolicy::WifiAction::BeginStation);
    const std::uint32_t delays[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
    for (std::uint32_t delay : delays) {
        now += 15000;
        CHECK(planner.tick(now, false) == netpolicy::WifiAction::DisconnectAttempt);
        CHECK(planner.status().retryDelayMs == delay);
        CHECK(planner.tick(now + delay - 1U, false) == netpolicy::WifiAction::None);
        now += delay;
        CHECK(planner.tick(now, false) == netpolicy::WifiAction::BeginStation);
    }
    CHECK(planner.tick(now + 1U, true) == netpolicy::WifiAction::None);
    CHECK(planner.status().state == netpolicy::WifiState::Connected);
    CHECK(planner.status().retryDelayMs == 1000);
    CHECK(planner.tick(now + 2U, false) == netpolicy::WifiAction::None);
    CHECK(planner.status().retryDelayMs == 1000);
    return true;
}

bool linkTransitionsAdvanceEpochAndSignalLossOnlyOnce() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, true);
    planner.tick(0, false);
    planner.tick(1, true);
    CHECK(planner.status().epoch == 1 && planner.status().connected);
    planner.tick(2, true);
    CHECK(planner.status().epoch == 1 && !planner.status().disconnectedEvent);
    planner.tick(3, false);
    CHECK(planner.status().epoch == 2 && planner.status().disconnectedEvent);
    CHECK(!planner.status().connected);
    planner.tick(4, false);
    CHECK(planner.status().epoch == 2 && !planner.status().disconnectedEvent);
    planner.tick(5, true);
    CHECK(planner.status().epoch == 3 && planner.status().connected);
    return true;
}

bool timeoutAndBackoffCrossMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 100U;
    netpolicy::WifiPlanner planner;
    planner.begin(start, true);
    CHECK(planner.tick(start, false) == netpolicy::WifiAction::BeginStation);
    CHECK(planner.tick(after(start, 14999), false) == netpolicy::WifiAction::None);
    CHECK(planner.tick(after(start, 15000), false) == netpolicy::WifiAction::DisconnectAttempt);
    CHECK(planner.tick(after(start, 15999), false) == netpolicy::WifiAction::None);
    CHECK(planner.tick(after(start, 16000), false) == netpolicy::WifiAction::BeginStation);
    CHECK(planner.tick(after(start, 16000), false) == netpolicy::WifiAction::None);
    return true;
}

bool connectedStateNeverReplaysOldAttemptDeadlineAfterWrap() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, true);
    planner.tick(0, false); planner.tick(1, true);
    const std::uint32_t times[] = {0x70000000U, 0xe0000000U, 0, 15000};
    for (std::uint32_t now : times) {
        CHECK(planner.tick(now, true) == netpolicy::WifiAction::None);
        CHECK(planner.status().state == netpolicy::WifiState::Connected);
    }
    CHECK(planner.status().attemptCount == 1);
    return true;
}

bool reinitializeMissingCredentialsDiscardsAttemptState() {
    netpolicy::WifiPlanner planner;
    planner.begin(0, true); planner.tick(0, false); planner.tick(1, true);
    planner.begin(2, false);
    CHECK(planner.tick(30000, false) == netpolicy::WifiAction::None);
    CHECK(planner.status().state == netpolicy::WifiState::MissingCredentials);
    CHECK(!planner.status().connected && planner.status().attemptCount == 0);
    return true;
}

bool authenticationIsClosedUntilConfiguredAndConnected() {
    netpolicy::SecurityPolicy policy;
    CHECK(!policy.configured());
    CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::NotConfigured);
    CHECK(policy.configure(view(kToken)) && policy.configured());
    CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Disconnected);
    policy.connectionChanged(1, true);
    CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::SessionInvalid);
    return true;
}

bool tokenLengthCharacterAndPlaceholderValidation() {
    netpolicy::SecurityPolicy policy;
    CHECK(!policy.configure({nullptr, 0}));
    CHECK(!policy.configure({nullptr, 32}));
    CHECK(!policy.configure(view("short")));
    CHECK(!policy.configure(view("RePlAcE_with_random_token_before_use_123")));
    CHECK(!policy.configure(view("PLACEHOLDER_should_never_be_used_as_token")));
    CHECK(!policy.configure(view("0123456789abcdef0123456789abcdef")));
    CHECK(!policy.configure(view("abcdefghijklmnopqrstuvwxyz012345")));
    char token[66];
    for (unsigned i = 0; i < 65; ++i) token[i] = static_cast<char>('a' + i % 26U);
    token[65] = 0;
    CHECK(!policy.configure({token, 31}));
    CHECK(policy.configure({token, 32}));
    CHECK(policy.configure({token, 64}));
    CHECK(!policy.configure({token, 65}));
    token[10] = '/'; CHECK(!policy.configure({token, 32}));
    token[10] = '+'; CHECK(!policy.configure({token, 32}));
    token[10] = '='; CHECK(!policy.configure({token, 32}));
    for (unsigned i = 0; i < 32; ++i) token[i] = 'A';
    CHECK(!policy.configure({token, 32}));
    CHECK(policy.configure(view(kToken)));
    return true;
}

bool badConfigurationRetiresExistingAuthenticationAndSession() {
    netpolicy::SecurityPolicy policy;
    CHECK(ready(policy));
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::Ok);
    CHECK(!policy.configure(view("PLACEHOLDER_configuration_must_be_replaced")));
    CHECK(!policy.configured() && !policy.sessionValid(1));
    CHECK(policy.authorize(1, postRequest()) == netpolicy::AuthResult::NotConfigured);
    CHECK(policy.configure(view(kToken)));
    CHECK(policy.authorize(1, postRequest()) == netpolicy::AuthResult::SessionInvalid);
    return true;
}

bool tokenMismatchAtEitherEndAndTruncationReject() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    char bad[sizeof(kToken)]; std::memcpy(bad, kToken, sizeof(kToken));
    netpolicy::RequestMeta request = postRequest();
    bad[0] = 'X'; request.bearer = view(bad);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    std::memcpy(bad, kToken, sizeof(kToken));
    bad[sizeof(kToken) - 2] = 'X'; request.bearer = view(bad);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    request.bearer = {kToken, sizeof(kToken) - 2};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    request.bearer = {nullptr, 0};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::Ok);
    return true;
}

bool getIsBearerOnlyButPostRequiresExactSession() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    netpolicy::RequestMeta request = postRequest(); request.session = {nullptr, 0};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::SessionInvalid);
    request.session = view(kOtherNonce);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::SessionInvalid);
    request.session = {kNonce, 31};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::SessionInvalid);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::Ok);
    return true;
}

bool sessionNonceShapeEpochAndConnectionAreValidated() {
    netpolicy::SecurityPolicy policy;
    CHECK(policy.configure(view(kToken)));
    CHECK(!policy.installSession(0, 0, view(kNonce)));
    policy.connectionChanged(4, true);
    CHECK(!policy.installSession(0, 3, view(kNonce)));
    CHECK(!policy.installSession(0, 4, {nullptr, 32}));
    CHECK(!policy.installSession(0, 4, {kNonce, 31}));
    CHECK(!policy.installSession(0, 4, view("gggggggggggggggggggggggggggggggg")));
    CHECK(policy.installSession(0, 4, view(kNonce)));
    CHECK(policy.sessionValid(0));
    CHECK(!policy.installSession(1, 4, view("bad")));
    CHECK(!policy.sessionValid(1));
    return true;
}

bool sessionExpiresAtEightHoursAndGetRemainsAvailableForRotation() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    const std::uint32_t age = netpolicy::SecurityPolicy::kSessionLifetimeMs;
    CHECK(policy.authorize(age - 1U, postRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(age, postRequest()) == netpolicy::AuthResult::Expired);
    CHECK(!policy.sessionValid(age));
    CHECK(policy.authorize(age, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.installSession(age, 1, view(kOtherNonce)));
    netpolicy::RequestMeta request = postRequest(); request.session = view(kOtherNonce);
    CHECK(policy.authorize(age, request) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(age, postRequest()) == netpolicy::AuthResult::SessionInvalid);
    return true;
}

bool expiryLatchesAndDoesNotReviveAfterObservedFullWrap() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    CHECK(!policy.sessionValid(netpolicy::SecurityPolicy::kSessionLifetimeMs));
    CHECK(!policy.sessionValid(0x70000000U));
    CHECK(!policy.sessionValid(0xe0000000U));
    CHECK(!policy.sessionValid(0));
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::Expired);
    return true;
}

bool sessionExpiryWorksAcrossMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 100U;
    netpolicy::SecurityPolicy policy; CHECK(ready(policy, start));
    const std::uint32_t age = netpolicy::SecurityPolicy::kSessionLifetimeMs;
    CHECK(policy.authorize(after(start, age - 1U), postRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(after(start, age), postRequest()) == netpolicy::AuthResult::Expired);
    return true;
}

bool disconnectAndEpochChangeInvalidateOldSession() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    policy.connectionChanged(1, true);
    CHECK(policy.sessionValid(0));
    policy.connectionChanged(2, false);
    CHECK(!policy.sessionValid(1));
    CHECK(policy.authorize(1, postRequest()) == netpolicy::AuthResult::Disconnected);
    policy.connectionChanged(3, true);
    CHECK(policy.authorize(2, postRequest()) == netpolicy::AuthResult::SessionInvalid);
    CHECK(!policy.installSession(2, 1, view(kNonce)));
    CHECK(policy.installSession(2, 3, view(kOtherNonce)));
    CHECK(policy.authorize(2, postRequest()) == netpolicy::AuthResult::SessionInvalid);
    netpolicy::RequestMeta request = postRequest(); request.session = view(kOtherNonce);
    CHECK(policy.authorize(2, request) == netpolicy::AuthResult::Ok);
    policy.connectionChanged(4, true);  // New epoch invalidates even if a loss callback was missed.
    CHECK(!policy.sessionValid(3));
    return true;
}

bool canonicalNumericHostAndExplicitPortAreAccepted() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    netpolicy::RequestMeta request = getRequest();
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Ok);
    request.host = view("192.168.1.50:80");
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Ok);
    request.originPresent = true; request.origin = view("http://192.168.1.50:80");
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Ok);
    request.host = view("192.168.1.50"); request.origin = view("http://192.168.1.50");
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Ok);
    return true;
}

bool dnsRebindingAndNoncanonicalHostsAreDenied() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    const char* hosts[] = {"attacker.example", "192.168.1.51", "192.168.1.50:8080",
        "192.168.001.50", "192.168.1.50.", "192.168.1.50 ", "user@192.168.1.50",
        "http://192.168.1.50", "192.168.1.50/"};
    for (const char* host : hosts) {
        netpolicy::RequestMeta request = getRequest(); request.host = view(host);
        CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    }
    return true;
}

bool originMustExactlyMatchHttpHostWhenPresent() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    const char* origins[] = {"", "null", "https://192.168.1.50", "http://attacker.example",
        "http://192.168.1.51", "http://192.168.1.50:80", "http://192.168.1.50/",
        "http://192.168.1.50.attacker.example"};
    for (const char* origin : origins) {
        netpolicy::RequestMeta request = getRequest();
        request.originPresent = true; request.origin = view(origin);
        CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    }
    netpolicy::RequestMeta request = getRequest();
    request.origin = view("http://attacker.example");  // Cannot conceal a supplied header with a false flag.
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    return true;
}

bool trustedExpectedIpMustItselfBeCanonical() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    const char* addresses[] = {"", "0.0.0.0", "255.255.255.255", "256.1.1.1", "192.168.01.50",
        "192.168.1", "192.168.1.50:80", "device.local"};
    for (const char* address : addresses) {
        netpolicy::RequestMeta request = getRequest();
        request.expectedIPv4 = view(address); request.host = view(address);
        CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    }
    return true;
}

bool requestLimitsAndMethodBodyRulesAreEnforced() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    netpolicy::RequestMeta request = postRequest();
    request.headerBytes = 1400; request.bodyBytes = 256;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Ok);
    request.headerBytes = 1401;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::TooLarge);
    request.headerBytes = 1400; request.bodyBytes = 257;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::TooLarge);
    request.bodyBytes = 0;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request = getRequest(); request.bodyBytes = 1;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request = getRequest(); request.method = view("OPTIONS");
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request.method = view("get");
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    return true;
}

bool malformedViewsFailWithoutDereferencingNullPointers() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    netpolicy::RequestMeta request = getRequest(); request.method = {nullptr, 3};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request = getRequest(); request.bearer = {nullptr, 32};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request = postRequest(); request.session = {nullptr, 32};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::InvalidRequest);
    request = getRequest(); request.host = {nullptr, 12};
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    request = getRequest(); request.origin = {nullptr, 8}; request.originPresent = true;
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    return true;
}

bool globalRateWindowAllowsTwelveAndResetsAtOneSecond() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    for (unsigned i = 0; i < 12; ++i)
        CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::RateLimited);
    CHECK(policy.authorize(999, getRequest()) == netpolicy::AuthResult::RateLimited);
    CHECK(policy.authorize(1000, getRequest()) == netpolicy::AuthResult::Ok);
    return true;
}

bool unauthorizedCallsDoNotSpendAuthenticatedRateBudget() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    netpolicy::RequestMeta request = postRequest(); request.bearer = view("invalid");
    for (unsigned i = 0; i < 20; ++i)
        CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    for (unsigned i = 0; i < 12; ++i)
        CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::RateLimited);
    return true;
}

bool stopExemptionOnlyAppliesAfterAuthenticationSessionOriginAndLimits() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    for (unsigned i = 0; i < 12; ++i)
        CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    netpolicy::RequestMeta stop = postRequest(); stop.isStop = true;
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::RateLimited);
    stop.bearer = view("invalid");
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::Unauthorized);
    stop = postRequest(); stop.isStop = true; stop.session = view(kOtherNonce);
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::SessionInvalid);
    stop = postRequest(); stop.isStop = true; stop.originPresent = true; stop.origin = view("null");
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::OriginDenied);
    stop = postRequest(); stop.isStop = true; stop.bodyBytes = 257;
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::TooLarge);
    stop = getRequest(); stop.isStop = true;
    CHECK(policy.authorize(0, stop) == netpolicy::AuthResult::InvalidRequest);
    return true;
}

bool rateWindowCrossesRolloverAndResetsOnNewConnection() {
    const std::uint32_t start = UINT32_MAX - 100U;
    netpolicy::SecurityPolicy policy; CHECK(ready(policy, start));
    for (unsigned i = 0; i < 12; ++i)
        CHECK(policy.authorize(start, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(after(start, 999), getRequest()) == netpolicy::AuthResult::RateLimited);
    CHECK(policy.authorize(after(start, 1000), getRequest()) == netpolicy::AuthResult::Ok);
    policy.connectionChanged(2, false); policy.connectionChanged(3, true);
    CHECK(policy.installSession(after(start, 1001), 3, view(kOtherNonce)));
    netpolicy::RequestMeta request = postRequest(); request.session = view(kOtherNonce);
    CHECK(policy.authorize(after(start, 1001), request) == netpolicy::AuthResult::Ok);
    return true;
}

bool independentPoliciesDoNotShareTokensSessionsOrLimits() {
    netpolicy::SecurityPolicy first, second;
    CHECK(ready(first)); CHECK(ready(second));
    first.connectionChanged(2, false);
    CHECK(first.authorize(0, getRequest()) == netpolicy::AuthResult::Disconnected);
    CHECK(second.authorize(0, postRequest()) == netpolicy::AuthResult::Ok);
    for (unsigned i = 0; i < 12; ++i) first.authorize(0, getRequest());
    CHECK(second.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    return true;
}

bool headerPreflightDoesNotConsumeOrCheckRateAllowance() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    for (unsigned i = 0; i < 30; ++i)
        CHECK(policy.checkRequest(0, postRequest()) == netpolicy::AuthResult::Ok);
    for (unsigned i = 0; i < 12; ++i)
        CHECK(policy.authorize(0, getRequest()) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::RateLimited);
    CHECK(policy.checkRequest(0, postRequest()) == netpolicy::AuthResult::Ok);
    netpolicy::RequestMeta parsedStop = postRequest(); parsedStop.isStop = true;
    CHECK(policy.authorize(0, parsedStop) == netpolicy::AuthResult::Ok);
    CHECK(policy.authorize(0, postRequest()) == netpolicy::AuthResult::RateLimited);
    return true;
}

bool preflightAndFinalAuthorizationRejectTheSameAuthenticationFailures() {
    netpolicy::SecurityPolicy policy; CHECK(ready(policy));
    netpolicy::RequestMeta request = postRequest(); request.bearer = view("invalid");
    CHECK(policy.checkRequest(0, request) == netpolicy::AuthResult::Unauthorized);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::Unauthorized);
    request = postRequest(); request.session = view(kOtherNonce);
    CHECK(policy.checkRequest(0, request) == netpolicy::AuthResult::SessionInvalid);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::SessionInvalid);
    request = postRequest(); request.origin = view("null"); request.originPresent = true;
    CHECK(policy.checkRequest(0, request) == netpolicy::AuthResult::OriginDenied);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::OriginDenied);
    request = postRequest(); request.bodyBytes = 257;
    CHECK(policy.checkRequest(0, request) == netpolicy::AuthResult::TooLarge);
    CHECK(policy.authorize(0, request) == netpolicy::AuthResult::TooLarge);
    const std::uint32_t expiry = netpolicy::SecurityPolicy::kSessionLifetimeMs;
    CHECK(policy.checkRequest(expiry, postRequest()) == netpolicy::AuthResult::Expired);
    CHECK(policy.authorize(expiry, postRequest()) == netpolicy::AuthResult::Expired);
    return true;
}

struct TestCase { const char* name; bool (*run)(); };
}  // namespace

int main() {
    const TestCase tests[] = {
        {"missing credentials never request Wi-Fi operations", missingCredentialsNeverRequestWifiOperations},
        {"configured startup starts one bounded attempt", configuredStartupStartsOneBoundedAttempt},
        {"backoff retries at exact deadline without busy loop", backoffRetriesAtExactDeadlineWithoutBusyLoop},
        {"exponential retry caps and resets after connection", exponentialRetryIsCappedAndConnectionResetsDelay},
        {"link transitions advance epoch and signal loss once", linkTransitionsAdvanceEpochAndSignalLossOnlyOnce},
        {"connection timeout and backoff cross millis rollover", timeoutAndBackoffCrossMillisRollover},
        {"connected state cannot replay old attempt after wrap", connectedStateNeverReplaysOldAttemptDeadlineAfterWrap},
        {"missing-credential reinit discards old attempt state", reinitializeMissingCredentialsDiscardsAttemptState},
        {"authentication closed until configured and connected", authenticationIsClosedUntilConfiguredAndConnected},
        {"token length shape and placeholder validation", tokenLengthCharacterAndPlaceholderValidation},
        {"bad configuration retires existing authentication", badConfigurationRetiresExistingAuthenticationAndSession},
        {"token mismatch at either end and truncation reject", tokenMismatchAtEitherEndAndTruncationReject},
        {"GET bearer only and POST exact session required", getIsBearerOnlyButPostRequiresExactSession},
        {"session nonce shape epoch and connection validation", sessionNonceShapeEpochAndConnectionAreValidated},
        {"session expires at eight hours and GET permits rotation", sessionExpiresAtEightHoursAndGetRemainsAvailableForRotation},
        {"observed session expiry cannot revive after full wrap", expiryLatchesAndDoesNotReviveAfterObservedFullWrap},
        {"session expiry crosses millis rollover", sessionExpiryWorksAcrossMillisRollover},
        {"disconnect and epoch change invalidate old session", disconnectAndEpochChangeInvalidateOldSession},
        {"canonical numeric Host and explicit port are accepted", canonicalNumericHostAndExplicitPortAreAccepted},
        {"DNS rebinding and noncanonical Hosts are denied", dnsRebindingAndNoncanonicalHostsAreDenied},
        {"present Origin must exactly match HTTP Host", originMustExactlyMatchHttpHostWhenPresent},
        {"trusted expected IP must itself be canonical", trustedExpectedIpMustItselfBeCanonical},
        {"request limits and method/body rules enforced", requestLimitsAndMethodBodyRulesAreEnforced},
        {"malformed views reject without null dereference", malformedViewsFailWithoutDereferencingNullPointers},
        {"global rate window permits twelve and exact reset", globalRateWindowAllowsTwelveAndResetsAtOneSecond},
        {"unauthorized calls cannot spend authenticated rate budget", unauthorizedCallsDoNotSpendAuthenticatedRateBudget},
        {"STOP exemption follows all authentication and size checks", stopExemptionOnlyAppliesAfterAuthenticationSessionOriginAndLimits},
        {"rate window crosses rollover and reconnect resets", rateWindowCrossesRolloverAndResetsOnNewConnection},
        {"policy instances have independent state", independentPoliciesDoNotShareTokensSessionsOrLimits},
        {"header preflight does not consume or check rate allowance", headerPreflightDoesNotConsumeOrCheckRateAllowance},
        {"preflight and final auth consistently reject bad authentication", preflightAndFinalAuthorizationRejectTheSameAuthenticationFailures}
    };
    unsigned passed = 0, failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("Network policy results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
