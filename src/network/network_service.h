#pragma once

#include <atomic>
#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "commands.h"
#include "net_policy.h"
#include "status_json.h"
#include "../services/services.h"

namespace dashboard {
class NetworkService {
public:
    // Called once after local feature initialization. With absent credentials,
    // fail closed: no radio, AP, HTTP listener or default administrator secret.
    void begin(services::Services* services = nullptr);
    bool linkUp() const { return linkEventUp_.load(); }
    std::uint32_t observedRevision() const { return revision_.load(); }
    bool take(std::uint32_t nowMs, Pending& command);
    bool current(const Pending&) const;
    void finish(const Pending&, DispatchResult);
    void publish(Snapshot& snapshot);
private:
    static void workerEntry(void* context);
    void worker();
    bool startHttp();
    static esp_err_t route(httpd_req_t* request);
    static esp_err_t notFound(httpd_req_t* request, httpd_err_code_t error);
    esp_err_t handle(httpd_req_t* request);
    esp_err_t statusRequest(httpd_req_t* request);
    esp_err_t commandRequest(httpd_req_t* request);
    esp_err_t serviceRequest(httpd_req_t* request);
    esp_err_t serviceReadRequest(httpd_req_t* request);
    esp_err_t serviceWriteRequest(httpd_req_t* request);
    bool receiveJson(httpd_req_t* request,char* body,std::size_t& size);
    netpolicy::AuthResult authorize(httpd_req_t*, bool stop, bool rate, std::uint32_t* authorizedRevision = nullptr);
    void headers(httpd_req_t* request);
    esp_err_t error(httpd_req_t*, const char* status, const char* code, const char* message);
    esp_err_t authError(httpd_req_t*, netpolicy::AuthResult);
    void event(WiFiEvent_t event);

    SemaphoreHandle_t mutex_ = nullptr;
    httpd_handle_t http_ = nullptr;
    netpolicy::SecurityPolicy security_;
    CommandQueue queue_;
    StatusEncoder encoder_;  // Owned exclusively by the application loop.
    std::atomic<std::uint32_t> revision_{1};
    std::atomic<bool> linkEventUp_{false};
    bool connected_ = false;
    std::uint32_t activeRevision_ = 0;
    std::uint32_t publishedRevision_ = 0;
    std::uint32_t publishedMs_ = 0;
    std::uint32_t retryMs_ = 0;
    std::uint32_t sequence_ = 0;
    const char* state_ = "missing_credentials";
    char session_[33] = {};
    char ip_[16] = {};
    char status_[kStatusBytes] = {};
    char work_[kStatusBytes] = {};  // Application-loop-owned serialization buffer.
    std::size_t statusLength_ = 0;
    services::Services* services_ = nullptr;
};
}  // namespace dashboard
