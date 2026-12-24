#include "lc_http/http_api.hpp"

#include <ArduinoJson.h>

#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "lwip/sockets.h"
#include "state_patch.hpp"

namespace lumicore {
namespace {

constexpr size_t kMaxBody = 1024;
constexpr int64_t kBodyTimeoutUs = 5'000'000;
// After an error the server reads the rest of the body to keep the connection usable. Above this
// size it is cheaper to close it.
constexpr size_t kMaxDiscard = 65536;

constexpr char kInfoUri[] = "/api/v1/info";
constexpr char kStateUri[] = "/api/v1/state";
constexpr char kConfigUri[] = "/api/v1/config";

ApiDeps deps;

const char* allowed_methods(const char* uri) {
    const std::string_view path(uri, strcspn(uri, "?#"));
    if (path == kStateUri)
        return "GET, PATCH, OPTIONS";
    if (path == kInfoUri || path == kConfigUri)
        return "GET, OPTIONS";
    return nullptr;
}

// The server writes a response in many small pieces. With Nagle's algorithm on, those wait for the
// client's delayed ACK, which adds about 200 ms.
void prepare_response(httpd_req_t* req) {
    const int on = 1;
    setsockopt(httpd_req_to_sockfd(req), IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
}

esp_err_t send_json(httpd_req_t* req, const JsonDocument& doc) {
    std::string body;
    serializeJson(doc, body);
    httpd_resp_set_type(req, "application/json");
    prepare_response(req);
    return httpd_resp_send(req, body.data(), body.size());
}

esp_err_t send_error(httpd_req_t* req, const ApiError& error) {
    JsonDocument doc;
    JsonObject object = doc["error"].to<JsonObject>();
    object["code"] = error.code;
    object["message"] = error.message;
    if (!error.key.empty())
        object["key"] = error.key;
    httpd_resp_set_status(req, error.status);
    const esp_err_t err = send_json(req, doc);
    return req->content_len > kMaxDiscard ? ESP_FAIL : err;
}

esp_err_t send_state(httpd_req_t* req, const LightState& state) {
    JsonDocument doc;
    doc["on"] = state.on;
    doc["brightness"] = state.brightness;
    doc["target_fps"] = state.target_fps;
    return send_json(req, doc);
}

esp_err_t get_info(httpd_req_t* req) {
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash_size = 0;
    esp_flash_get_size(nullptr, &flash_size);
    const NetStatus net = deps.net();
    const LightStats stats = deps.stats();

    JsonDocument doc;
    doc["version"] = kVersion;
    doc["chip"]["model"] = CONFIG_IDF_TARGET;
    doc["chip"]["cores"] = chip.cores;
    doc["flash_size"] = flash_size;
    doc["heap"]["free"] = esp_get_free_heap_size();
    doc["heap"]["min_free"] = esp_get_minimum_free_heap_size();
    doc["uptime_s"] = esp_timer_get_time() / 1'000'000;
    JsonObject network = doc["network"].to<JsonObject>();
    network["connected"] = net.connected;
    network["portal_active"] = net.portal_active;
    network["ssid"] = net.ssid;
    network["ip"] = net.ip;
    network["hostname"] = net.hostname;
    JsonObject light = doc["light"].to<JsonObject>();
    light["fps"] = stats.fps;
    light["render_us"] = stats.render_us;
    light["wire_us"] = stats.wire_us;
    light["max_late_us"] = stats.max_late_us;
    return send_json(req, doc);
}

const char* name(PixelType type) {
    switch (type) {
        case PixelType::Ws2812:
            return "ws2812";
        case PixelType::Sk6812Rgbw:
            return "sk6812_rgbw";
        case PixelType::Apa102:
            return "apa102";
    }
    return "unknown";
}

const char* name(ColorOrder order) {
    switch (order) {
        case ColorOrder::Rgb:
            return "rgb";
        case ColorOrder::Rbg:
            return "rbg";
        case ColorOrder::Grb:
            return "grb";
        case ColorOrder::Gbr:
            return "gbr";
        case ColorOrder::Brg:
            return "brg";
        case ColorOrder::Bgr:
            return "bgr";
    }
    return "unknown";
}

esp_err_t get_config(httpd_req_t* req) {
    const DeviceConfig config = deps.config();
    JsonDocument doc;
    doc["device_name"] = config.device_name;
    doc["hostname"] = config.hostname;
    JsonObject led = doc["led"].to<JsonObject>();
    led["pixel_type"] = name(config.pixel_type);
    led["color_order"] = name(config.color_order);
    led["data_pin"] = config.data_pin;
    if (config.pixel_type == PixelType::Apa102)
        led["clock_pin"] = config.clock_pin;
    led["count"] = config.led_count;
    return send_json(req, doc);
}

esp_err_t get_state(httpd_req_t* req) {
    return send_state(req, deps.state());
}

esp_err_t patch_state(httpd_req_t* req) {
    // The server does not decode chunked bodies and would read them as the next request.
    if (httpd_req_get_hdr_value_len(req, "Transfer-Encoding") > 0) {
        send_error(req,
                   {"411 Length Required", "length_required", "send a Content-Length header", ""});
        return ESP_FAIL;
    }
    if (req->content_len > kMaxBody)
        return send_error(req,
                          {"413 Content Too Large",
                           "body_too_large",
                           "body is limited to " + std::to_string(kMaxBody) + " bytes",
                           ""});

    std::string body(req->content_len, '\0');
    const int64_t deadline = esp_timer_get_time() + kBodyTimeoutUs;
    for (size_t received = 0; received < body.size();) {
        const int n = httpd_req_recv(req, body.data() + received, body.size() - received);
        if (n == HTTPD_SOCK_ERR_TIMEOUT || (n > 0 && esp_timer_get_time() > deadline)) {
            send_error(req, {"408 Request Timeout", "timeout", "body did not arrive in time", ""});
            return ESP_FAIL;
        }
        if (n <= 0)
            return ESP_FAIL;
        received += n;
    }

    LightState state = deps.state();
    if (const auto error = apply_state_patch(body, state))
        return send_error(req, *error);
    deps.set_state(state);
    return send_state(req, state);
}

esp_err_t preflight(httpd_req_t* req) {
    prepare_response(req);
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", allowed_methods(req->uri));
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
    httpd_resp_set_hdr(req, "Access-Control-Max-Age", "600");
    return httpd_resp_send(req, nullptr, 0);
}

esp_err_t not_found(httpd_req_t* req, httpd_err_code_t) {
    return send_error(req, {"404 Not Found", "not_found", "no such resource", ""});
}

esp_err_t method_not_allowed(httpd_req_t* req, httpd_err_code_t) {
    if (const char* methods = allowed_methods(req->uri))
        httpd_resp_set_hdr(req, "Allow", methods);
    return send_error(
        req,
        {"405 Method Not Allowed", "method_not_allowed", "method not supported here", ""});
}

// Requests the server rejects before routing. The connection cannot be reused after these.
esp_err_t rejected(httpd_req_t* req, httpd_err_code_t code) {
    ApiError error{"400 Bad Request", "bad_request", "malformed HTTP request", ""};
    if (code == HTTPD_408_REQ_TIMEOUT)
        error = {"408 Request Timeout", "timeout", "request did not arrive in time", ""};
    else if (code == HTTPD_414_URI_TOO_LONG)
        error = {"414 URI Too Long", "uri_too_long", "URI is too long", ""};
    else if (code == HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE)
        error = {"431 Request Header Fields Too Large",
                 "headers_too_large",
                 "headers too long",
                 ""};
    else if (code == HTTPD_500_INTERNAL_SERVER_ERROR)
        error = {"500 Internal Server Error", "internal_error", "internal server error", ""};
    else if (code == HTTPD_501_METHOD_NOT_IMPLEMENTED)
        error = {"501 Not Implemented", "method_not_implemented", "unknown HTTP method", ""};
    else if (code == HTTPD_505_VERSION_NOT_SUPPORTED)
        error = {"505 HTTP Version Not Supported", "http_version", "use HTTP/1.1", ""};
    send_error(req, error);

    // Closing with unread input resets the connection, and the client may lose the response.
    char discard[128];
    for (int i = 0; i < 64; i++) {
        if (recv(httpd_req_to_sockfd(req), discard, sizeof(discard), MSG_DONTWAIT) <= 0)
            break;
    }
    return ESP_FAIL;
}

}  // namespace

esp_err_t http_api_start(httpd_handle_t server, ApiDeps api_deps) {
    deps = std::move(api_deps);

    struct Route {
        const char* uri;
        httpd_method_t method;
        esp_err_t (*handler)(httpd_req_t*);
    };
    // OPTIONS is registered per route: a wildcard would turn every unknown URL into a 405.
    constexpr Route kRoutes[] = {
        {kInfoUri, HTTP_GET, get_info},
        {kInfoUri, HTTP_OPTIONS, preflight},
        {kStateUri, HTTP_GET, get_state},
        {kStateUri, HTTP_PATCH, patch_state},
        {kStateUri, HTTP_OPTIONS, preflight},
        {kConfigUri, HTTP_GET, get_config},
        {kConfigUri, HTTP_OPTIONS, preflight},
    };
    for (const Route& route : kRoutes) {
        httpd_uri_t uri = {};
        uri.uri = route.uri;
        uri.method = route.method;
        uri.handler = route.handler;
        if (esp_err_t err = httpd_register_uri_handler(server, &uri); err != ESP_OK)
            return err;
    }
    for (httpd_err_code_t code : {HTTPD_400_BAD_REQUEST,
                                  HTTPD_408_REQ_TIMEOUT,
                                  HTTPD_414_URI_TOO_LONG,
                                  HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE,
                                  HTTPD_500_INTERNAL_SERVER_ERROR,
                                  HTTPD_501_METHOD_NOT_IMPLEMENTED,
                                  HTTPD_505_VERSION_NOT_SUPPORTED}) {
        if (esp_err_t err = httpd_register_err_handler(server, code, rejected); err != ESP_OK)
            return err;
    }
    return ESP_OK;
}

esp_err_t http_api_install_404(httpd_handle_t server) {
    esp_err_t err = httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, not_found);
    if (err != ESP_OK)
        return err;
    return httpd_register_err_handler(server, HTTPD_405_METHOD_NOT_ALLOWED, method_not_allowed);
}

}  // namespace lumicore
