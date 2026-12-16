#include "network_service.h"

#include <cstdio>
#include <cstring>
#include <esp_system.h>
#include "web_assets.h"
#include "local_config.h"

namespace {
netpolicy::StringView view(const char* s) { return {s, std::strlen(s)}; }
bool takeLock(SemaphoreHandle_t mutex) { return mutex && xSemaphoreTake(mutex, 0) == pdTRUE; }
bool header(httpd_req_t* request, const char* name, char* buffer, std::size_t capacity) {
    const std::size_t length = httpd_req_get_hdr_value_len(request, name);
    if (length >= capacity) return false;
    buffer[0] = '\0';
    return length == 0 || httpd_req_get_hdr_value_str(request, name, buffer, capacity) == ESP_OK;
}
const char* wifiState(netpolicy::WifiState s) {
    switch (s) {
    case netpolicy::WifiState::MissingCredentials: return "missing_credentials";
    case netpolicy::WifiState::Connecting: return "connecting";
    case netpolicy::WifiState::Connected: return "connected";
    case netpolicy::WifiState::Backoff: return "backoff";
    default: return "disconnected";
    }
}
bool wifiConfigured(dashboard::LocalCredentials credentials) {
    const std::size_t ssid = std::strlen(credentials.ssid);
    const std::size_t password = std::strlen(credentials.password);
    return ssid > 0 && ssid <= 32 && password >= 8 && password <= 63 &&
           std::strstr(credentials.ssid, "REPLACE") == nullptr;
}
}  // namespace

namespace dashboard {
void NetworkService::begin(services::Services* services) {
    services_=services;
    mutex_ = xSemaphoreCreateMutex();
    if (!mutex_) return;
    const auto credentials = localCredentials();
    if (!wifiConfigured(credentials) || !security_.configure(view(credentials.token))) {
        Serial.println("[network] disabled: configure ignored secrets.h (Wi-Fi and API token)");
        return;
    }
    // Wi-Fi driver and HTTP lifecycle calls may block internally. A dedicated
    // low-priority I/O worker owns them; they never run in the control loop.
    if (xTaskCreatePinnedToCore(workerEntry, "smart-home-net", 6144, this, 1, nullptr, 0) != pdPASS)
        Serial.println("[network] disabled: worker allocation failed");
}
void NetworkService::workerEntry(void* context) { static_cast<NetworkService*>(context)->worker(); }
void NetworkService::event(WiFiEvent_t eventId) {
    if (eventId == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
        linkEventUp_.store(true);
        revision_.fetch_add(1);
    } else if (eventId == ARDUINO_EVENT_WIFI_STA_DISCONNECTED || eventId == ARDUINO_EVENT_WIFI_STA_LOST_IP) {
        linkEventUp_.store(false);
        revision_.fetch_add(1);  // Catch even an outage shorter than status polling.
    }
}
void NetworkService::worker() {
    const auto credentials = localCredentials();
    WiFi.persistent(false);  // Do not write real credentials to NVS.
    WiFi.setAutoReconnect(false);
    WiFi.onEvent([this](arduino_event_id_t id, arduino_event_info_t) { event(id); });
    if (!WiFi.mode(WIFI_STA)) {
        if (takeLock(mutex_)) { state_ = "wifi_unavailable"; xSemaphoreGive(mutex_); }
        vTaskDelete(nullptr); return;
    }
    if (!startHttp()) {
        if (takeLock(mutex_)) { state_ = "server_unavailable"; xSemaphoreGive(mutex_); }
        WiFi.disconnect(false, false); WiFi.mode(WIFI_OFF);
        vTaskDelete(nullptr); return;
    }
    netpolicy::WifiPlanner planner;
    planner.begin(millis(), true);
    std::uint32_t observed = 0;
    const char* reportedState = nullptr;
    std::uint32_t reportedRevision = 0;
    for (;;) {
        const std::uint32_t now = millis();
        const bool link = linkEventUp_.load() && WiFi.status() == WL_CONNECTED;
        const auto action = planner.tick(now, link);
        std::uint32_t revision = revision_.load();
        char address[16] = {};
        if (link) {
            const IPAddress ip = WiFi.localIP();
            snprintf(address, sizeof(address), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        }
        if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
            if (link && activeRevision_ == revision && !security_.sessionValid(now)) {
                revision = revision_.fetch_add(1) + 1;  // Rotate session, discard every queued intent.
            }
            if (observed != revision || connected_ != link) {
                observed = revision; activeRevision_ = revision; connected_ = link;
                security_.connectionChanged(revision, link);
                queue_.connection(revision, link);
                statusLength_ = 0; publishedRevision_ = 0;
                std::memcpy(ip_, address, sizeof(ip_));
                session_[0] = '\0';
                if (link) {
                    std::uint8_t random[16]; esp_fill_random(random, sizeof(random));
                    static const char hex[] = "0123456789abcdef";
                    for (std::size_t i = 0; i < sizeof(random); ++i) {
                        session_[2*i] = hex[random[i] >> 4]; session_[2*i+1] = hex[random[i] & 15];
                    }
                    session_[32] = '\0';
                    security_.installSession(now, revision, view(session_));
                }
            }
            state_ = wifiState(planner.status().state); retryMs_ = planner.status().retryDelayMs;
            xSemaphoreGive(mutex_);
        }
        const char* currentState = wifiState(planner.status().state);
        if (currentState != reportedState || revision != reportedRevision) {
            char message[112];
            const int n = snprintf(message, sizeof(message), "[network] %s ip=%s epoch=%lu\n", currentState,
                link ? address : "unavailable", static_cast<unsigned long>(revision));
            if (n > 0 && n < static_cast<int>(sizeof(message)) && Serial.availableForWrite() >= n) {
                Serial.write(reinterpret_cast<const uint8_t*>(message), n);
                reportedState = currentState; reportedRevision = revision;
            }
        }
        if (action == netpolicy::WifiAction::BeginStation)
            WiFi.begin(credentials.ssid, credentials.password);
        else if (action == netpolicy::WifiAction::DisconnectAttempt) WiFi.disconnect(false, false);
        // HTTPD stays alive across outages; httpd_stop is blocking and is never
        // called from this loop, a request callback or the safety-control owner.
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
bool NetworkService::startHttp() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.core_id = 0; config.task_priority = 2; config.stack_size = 12288;
    config.server_port = 80; config.max_open_sockets = 4; config.backlog_conn = 4;
    config.max_uri_handlers = 11; config.max_resp_headers = 12;
    config.lru_purge_enable = true; config.recv_wait_timeout = 1; config.send_wait_timeout = 1;
    if (httpd_start(&http_, &config) != ESP_OK) return false;
    const char* paths[] = {"/", "/styles.css", "/app.js", "/services.js", "/api/status", "/api/commands"};
    for (const char* path : paths) {
        httpd_uri_t uri = {};
        uri.uri = path; uri.method = std::strcmp(path, "/api/commands") == 0 ? HTTP_POST : HTTP_GET;
        uri.handler = route; uri.user_ctx = this;
        if (httpd_register_uri_handler(http_, &uri) != ESP_OK) {
            // Startup-only I/O worker cleanup, never the control loop/handler.
            httpd_stop(http_); http_ = nullptr; return false;
        }
    }
    const char* servicePaths[]={"/api/configuration","/api/schedules","/api/time"};
    for (const char* path:servicePaths) {
        const unsigned methods=std::strcmp(path,"/api/time")==0?1U:2U;
        for (unsigned i=0;i<methods;++i) {
            httpd_uri_t uri={}; uri.uri=path; uri.method=i?HTTP_POST:HTTP_GET; uri.handler=route; uri.user_ctx=this;
            if (httpd_register_uri_handler(http_,&uri)!=ESP_OK) { httpd_stop(http_); http_=nullptr; return false; }
        }
    }
    if (httpd_register_err_handler(http_, HTTPD_404_NOT_FOUND, notFound) != ESP_OK) {
        httpd_stop(http_); http_ = nullptr; return false;
    }
    return true;
}
void NetworkService::headers(httpd_req_t* r) {
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "Connection", "close");
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(r, "Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:; base-uri 'none'; frame-ancestors 'none'; form-action 'self'");
}
esp_err_t NetworkService::error(httpd_req_t* r, const char* status, const char* code, const char* message) {
    headers(r); httpd_resp_set_status(r, status); httpd_resp_set_type(r, "application/json");
    char body[256];
    const int n = snprintf(body, sizeof(body), "{\"ok\":false,\"error\":\"%s\",\"message\":\"%s\"}", code, message);
    if (n > 0 && n < static_cast<int>(sizeof(body))) httpd_resp_send(r, body, n);
    // Returning failure is intentional: don't let HTTPD drain an unread large
    // Content-Length after an early rejection. It closes the client socket.
    return ESP_FAIL;
}
esp_err_t NetworkService::authError(httpd_req_t* r, netpolicy::AuthResult a) {
    using A = netpolicy::AuthResult;
    if (a == A::RateLimited) return error(r, "429 Too Many Requests", "rate_limited", "Please wait before another request");
    if (a == A::TooLarge) return error(r, "413 Payload Too Large", "payload_too_large", "Request exceeds the configured limits");
    if (a == A::OriginDenied) return error(r, "403 Forbidden", "origin_denied", "Use the device local IP and matching origin");
    if (a == A::NotConfigured || a == A::Disconnected) return error(r, "503 Service Unavailable", "offline", "Network control is unavailable");
    if (a == A::InvalidRequest) return error(r, "400 Bad Request", "invalid_request", "Invalid request metadata");
    return error(r, "401 Unauthorized", "unauthorized", "A valid token and current command session are required");
}
netpolicy::AuthResult NetworkService::authorize(httpd_req_t* r, bool stop, bool rate, std::uint32_t* authorizedRevision) {
    using A = netpolicy::AuthResult;
    char host[24], origin[64], authorization[73], session[34];
    if (!header(r, "Host", host, sizeof(host)) || !header(r, "Origin", origin, sizeof(origin)) ||
        !header(r, "Authorization", authorization, sizeof(authorization)) || !header(r, "X-Session", session, sizeof(session))) return A::TooLarge;
    const bool originPresent = httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof(origin)) == ESP_OK;
    const char* token = std::strncmp(authorization, "Bearer ", 7) == 0 ? authorization + 7 : "";
    if (!takeLock(mutex_)) return A::Disconnected;
    A result = A::Disconnected;
    if (connected_ && activeRevision_ == revision_.load() && linkEventUp_.load()) {
        netpolicy::RequestMeta meta = {view(r->method == HTTP_GET ? "GET" : "POST"), view(host), view(origin),
            view(token), view(session), view(ip_), r->content_len,
            std::strlen(host)+std::strlen(origin)+std::strlen(authorization)+std::strlen(session), stop,
            originPresent};
        result = rate ? security_.authorize(millis(), meta) : security_.checkRequest(millis(), meta);
        if (result == A::Ok && authorizedRevision) *authorizedRevision = activeRevision_;
    }
    xSemaphoreGive(mutex_); return result;
}
esp_err_t NetworkService::route(httpd_req_t* r) { return static_cast<NetworkService*>(r->user_ctx)->handle(r); }
esp_err_t NetworkService::notFound(httpd_req_t* r, httpd_err_code_t) {
    httpd_resp_set_status(r, "404 Not Found"); httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store"); httpd_resp_set_hdr(r, "Connection", "close");
    httpd_resp_sendstr(r, "{\"ok\":false,\"error\":\"not_found\",\"message\":\"Endpoint not found\"}");
    return ESP_FAIL;
}
esp_err_t NetworkService::handle(httpd_req_t* r) {
    if (std::strchr(r->uri, '?')) return error(r, "400 Bad Request", "invalid_request", "Query parameters are not supported");
    if (std::strcmp(r->uri, "/api/status") == 0) return statusRequest(r);
    if (std::strcmp(r->uri, "/api/commands") == 0) return commandRequest(r);
    if (std::strcmp(r->uri,"/api/configuration")==0 || std::strcmp(r->uri,"/api/schedules")==0 ||
        std::strcmp(r->uri,"/api/time")==0) return serviceRequest(r);
    if (r->content_len != 0) return error(r, "400 Bad Request", "invalid_request", "Static GET requests have no body");
    headers(r); httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
    for (const auto& asset : embedded_web::assets) {
        if (std::strcmp(r->uri, asset.path) == 0) {
            httpd_resp_set_type(r, asset.mime);
            return httpd_resp_send(r, reinterpret_cast<const char*>(asset.data), asset.length);
        }
    }
    return error(r, "404 Not Found", "not_found", "Endpoint not found");
}
esp_err_t NetworkService::statusRequest(httpd_req_t* r) {
    const auto auth = authorize(r, false, true);
    if (auth != netpolicy::AuthResult::Ok) return authError(r, auth);
    char copy[kStatusBytes]; std::size_t length = 0;
    if (!takeLock(mutex_)) return error(r, "503 Service Unavailable", "busy", "Status temporarily unavailable");
    if (publishedRevision_ == revision_.load() && statusLength_ &&
        static_cast<std::uint32_t>(millis() - publishedMs_) < 1500) {
        length = statusLength_; std::memcpy(copy, status_, length);
    }
    xSemaphoreGive(mutex_);
    if (!length) return error(r, "503 Service Unavailable", "stale_status", "A fresh controller snapshot is unavailable");
    headers(r); httpd_resp_set_type(r, "application/json");
    return httpd_resp_send(r, copy, length);
}
bool NetworkService::receiveJson(httpd_req_t* r,char* body,std::size_t& size) {
    auto fail=[&](httpd_req_t* request,const char* status,const char* code,const char* message) { error(request,status,code,message); return false; };
    char type[40], transfer[2];
    const bool transferPresent = httpd_req_get_hdr_value_str(r, "Transfer-Encoding", transfer, sizeof(transfer)) != ESP_ERR_NOT_FOUND;
    if (!header(r, "Content-Type", type, sizeof(type)) || std::strcmp(type, "application/json") != 0 ||
        transferPresent)
        return fail(r, "415 Unsupported Media Type", "unsupported_content", "Use application/json with Content-Length");
    const auto auth = authorize(r, false, false);
    if (auth != netpolicy::AuthResult::Ok) { authError(r,auth); return false; }
    std::size_t offset = 0; unsigned reads = 0;
    const std::uint32_t started = millis();
    while (offset < r->content_len && reads++ < 8) {
        const int n = httpd_req_recv(r, body + offset, r->content_len - offset);
        if (n <= 0) return fail(r, "408 Request Timeout", "request_timeout", "Request body was incomplete");
        offset += static_cast<std::size_t>(n);
        if (static_cast<std::uint32_t>(millis()-started) >= 1000)
            return fail(r, "408 Request Timeout", "request_timeout", "Request body took too long");
    }
    if (offset != r->content_len) return fail(r, "400 Bad Request", "incomplete_body", "Request body was too fragmented");
    size=offset; return true;
}
esp_err_t NetworkService::commandRequest(httpd_req_t* r) {
    char body[257]; std::size_t offset=0;
    if (!receiveJson(r,body,offset)) return ESP_FAIL;
    Command command;
    const auto parsed = parseCommand(body, offset, command);
    if (parsed != ParseResult::Ok) return error(r, "400 Bad Request", parseError(parsed), "Command does not match the documented schema");
    std::uint32_t authorizedRevision = 0;
    const auto rateAuth = authorize(r, isStop(command), true, &authorizedRevision);
    if (rateAuth != netpolicy::AuthResult::Ok) return authError(r, rateAuth);
    if (!takeLock(mutex_)) return error(r, "503 Service Unavailable", "busy", "Command queue is busy");
    std::uint32_t id = 0;
    const auto queued = authorizedEpochCurrent(authorizedRevision, activeRevision_, revision_.load(),
                                              linkEventUp_.load(), security_.sessionValid(millis())) ?
        queue_.enqueue(millis(), command, id) : EnqueueResult::Offline;
    char session[33]; std::memcpy(session, session_, sizeof(session));
    xSemaphoreGive(mutex_);
    if (queued != EnqueueResult::Queued) return error(r, "503 Service Unavailable", "queue_unavailable", "Command was not queued; no automatic retry");
    headers(r); httpd_resp_set_status(r, "202 Accepted"); httpd_resp_set_type(r, "application/json");
    char response[112];
    const int n = snprintf(response, sizeof(response), "{\"ok\":true,\"id\":%lu,\"session\":\"%s\"}", static_cast<unsigned long>(id), session);
    return httpd_resp_send(r, response, n);
}

esp_err_t NetworkService::serviceRequest(httpd_req_t* r) {
    if (!services_) return error(r,"503 Service Unavailable","services_unavailable","Time and configuration service is unavailable");
    return r->method==HTTP_GET?serviceReadRequest(r):serviceWriteRequest(r);
}
esp_err_t NetworkService::serviceReadRequest(httpd_req_t* r) {
    std::uint32_t authorizedRevision=0;
    const auto auth=authorize(r,false,true,&authorizedRevision);
    if (auth!=netpolicy::AuthResult::Ok) return authError(r,auth);
    char copy[8192];
    const auto size=services_->copyStatus(copy,sizeof(copy),millis(),authorizedRevision);
    if (!size) return error(r,"503 Service Unavailable","stale_status","A fresh configuration snapshot is unavailable");
    headers(r); httpd_resp_set_type(r,"application/json"); return httpd_resp_send(r,copy,size);
}
esp_err_t NetworkService::serviceWriteRequest(httpd_req_t* r) {
    char body[257]; std::size_t size=0;
    if (!receiveJson(r,body,size)) return ESP_FAIL;
    services::Mutation mutation={};
    const auto parsed=services::parseMutation(std::strcmp(r->uri,"/api/schedules")==0,body,size,mutation);
    if (parsed!=ParseResult::Ok) return error(r,"400 Bad Request",parseError(parsed),"Settings do not match the documented schema");
    std::uint32_t authorizedRevision=0;
    const auto auth=authorize(r,false,true,&authorizedRevision);
    if (auth!=netpolicy::AuthResult::Ok) return authError(r,auth);
    if (!takeLock(mutex_)) return error(r,"503 Service Unavailable","busy","Settings queue is busy");
    std::uint32_t id=0;
    const bool queued=authorizedEpochCurrent(authorizedRevision,activeRevision_,revision_.load(),
        linkEventUp_.load(),security_.sessionValid(millis())) && services_->enqueue(mutation,authorizedRevision,millis(),id);
    char session[33]; std::memcpy(session,session_,sizeof(session)); xSemaphoreGive(mutex_);
    if (!queued) return error(r,"503 Service Unavailable","queue_unavailable","Settings request was not queued");
    headers(r); httpd_resp_set_status(r,"202 Accepted"); httpd_resp_set_type(r,"application/json");
    char response[112]; const int n=snprintf(response,sizeof(response),"{\"ok\":true,\"id\":%lu,\"session\":\"%s\"}",static_cast<unsigned long>(id),session);
    return httpd_resp_send(r,response,n);
}
bool NetworkService::take(std::uint32_t nowMs, Pending& command) {
    if (!takeLock(mutex_)) return false;
    const bool ready = connected_ && linkEventUp_.load() && activeRevision_ == revision_.load() && security_.sessionValid(nowMs);
    const bool result = ready && queue_.take(nowMs, command);
    xSemaphoreGive(mutex_); return result;
}
bool NetworkService::current(const Pending& p) const {
    return p.epoch == revision_.load() && linkEventUp_.load();
}
void NetworkService::finish(const Pending& p, DispatchResult result) {
    if (!takeLock(mutex_)) return;  // Missing acknowledgement is never reported as success.
    if (current(p)) queue_.finish(p, result);
    xSemaphoreGive(mutex_);
}
void NetworkService::publish(Snapshot& s) {
    if (!takeLock(mutex_)) return;
    s.sequence = ++sequence_; s.epoch = activeRevision_; s.connected = connected_;
    s.networkState = state_; s.retryMs = retryMs_;
    std::memcpy(s.session, session_, sizeof(s.session)); std::memcpy(s.ip, ip_, sizeof(s.ip));
    s.outcomeCount = queue_.outcomeCount();
    for (std::size_t i = 0; i < s.outcomeCount; ++i) s.outcomes[i] = queue_.outcome(i);
    xSemaphoreGive(mutex_);
    const auto length = encoder_.encode(s, work_, sizeof(work_));
    if (!length || !takeLock(mutex_)) return;
    if (s.epoch == activeRevision_ && s.epoch == revision_.load()) {
        std::memcpy(status_, work_, length); statusLength_ = length;
        publishedRevision_ = s.epoch; publishedMs_ = millis();
    }
    xSemaphoreGive(mutex_);
}
}  // namespace dashboard
