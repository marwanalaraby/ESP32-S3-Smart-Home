#pragma once

namespace dashboard {
struct LocalCredentials { const char* ssid; const char* password; const char* token; };
// Dedicated translation unit keeps provisioning separate from networking policy.
// Pointers refer to static configuration; never return these values to HTTP/logs.
LocalCredentials localCredentials();
}  // namespace dashboard
