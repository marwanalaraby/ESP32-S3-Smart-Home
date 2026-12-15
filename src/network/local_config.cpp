#include "local_config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

namespace dashboard {
LocalCredentials localCredentials() {
    return {smart_home_secrets::kWifiSsid, smart_home_secrets::kWifiPassword,
            smart_home_secrets::kApiToken};
}
}  // namespace dashboard
