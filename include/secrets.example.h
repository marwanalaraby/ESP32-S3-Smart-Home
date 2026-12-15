#pragma once

// Copy to ignored include/secrets.h and fill locally. Never commit that copy.
// Require a WPA2-compatible network and a randomly generated 32..64 character
// URL-safe bearer token. Empty values disable networking; no default password.
namespace smart_home_secrets {
constexpr char kWifiSsid[] = "";
constexpr char kWifiPassword[] = "";
constexpr char kApiToken[] = "";
}  // namespace smart_home_secrets
