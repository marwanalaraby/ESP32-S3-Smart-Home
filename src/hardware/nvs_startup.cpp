#include <esp_err.h>
#include <nvs_flash.h>
#include <atomic>
#include "nvs_startup_policy.h"

// Link --wrap keeps the pinned framework intact. The journal's ordinary NVS
// commit/garbage-collection operations remain untouched; only init-result
// handling is changed to prevent Arduino's implicit destructive reformat.
extern "C" esp_err_t __real_nvs_flash_init(void);
namespace { std::atomic<int> observed{ESP_OK}; }
extern "C" esp_err_t __wrap_nvs_flash_init(void) {
    const auto result=__real_nvs_flash_init();
    observed.store(result);
    return startup_storage::initializationResult(result,ESP_ERR_NVS_NO_FREE_PAGES,
        ESP_ERR_NVS_NEW_VERSION_FOUND,ESP_ERR_INVALID_STATE);
}
namespace startup_storage {
int observedInitializationResult() { return observed.load(); }
}
