#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_server.h"
#include "mdns.h"
#include "wifi_prov.h"

static const char *TAG = "wifi_prov";

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define NVS_NAMESPACE      "wifi_prov"
#define NVS_KEY_SSID       "ssid"
#define NVS_KEY_PASS       "pass"
#define MAX_SCAN_RESULTS   20

static EventGroupHandle_t s_wifi_event_group;
static wifi_prov_state_t  s_state    = WIFI_PROV_STATE_IDLE;
static wifi_prov_cb_t     s_callback = NULL;
static httpd_handle_t     s_server   = NULL;
static char s_ssid[33]     = {0};
static char s_password[65] = {0};

static void notify_state_change(wifi_prov_state_t new_state)
{
    s_state = new_state;
    if (s_callback) {
        s_callback(new_state);
    }
}

static int hex_to_int(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

static void url_decode(char *dst, const char *src, size_t dst_len)
{
    size_t i = 0;
    while (*src && i < dst_len - 1) {
        if (*src == '%' && src[1] && src[2]) {
            *dst++ = (char)(hex_to_int(src[1]) * 16 + hex_to_int(src[2]));
            src += 3;
        } else if (*src == '+') {
            *dst++ = ' ';
            src++;
        } else {
            *dst++ = *src++;
        }
        i++;
    }
    *dst = '\0';
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
        case WIFI_EVENT_STA_START:
            esp_wifi_connect();
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
            break;
        case WIFI_EVENT_AP_STACONNECTED: {
            wifi_event_ap_staconnected_t *ev = event_data;
            ESP_LOGI(TAG, "Station " MACSTR " joined AID=%d",
                     MAC2STR(ev->mac), ev->aid);
            break;
        }
        case WIFI_EVENT_AP_STADISCONNECTED: {
            wifi_event_ap_stadisconnected_t *ev = event_data;
            ESP_LOGI(TAG, "Station " MACSTR " left AID=%d",
                     MAC2STR(ev->mac), ev->aid);
            break;
        }
        default:
            break;
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&ev->ip_info.ip));
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static const char HTML_PAGE[] =
"<!DOCTYPE html><html><head>"
"<meta charset=\"UTF-8\">"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
"<title>PetPal WiFi Setup</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{background:#1a1a2e;color:#eee;font-family:system-ui,sans-serif;"
"display:flex;justify-content:center;align-items:center;min-height:100vh}"
".c{background:#16213e;padding:2rem;border-radius:12px;width:90%;max-width:400px;"
"box-shadow:0 0 20px rgba(0,255,200,.1)}"
"h1{color:#00ffc8;text-align:center;margin-bottom:1.5rem;font-size:1.4rem}"
"label{display:block;margin-bottom:.3rem;color:#aaa;font-size:.9rem}"
"input,select{width:100%;padding:.7rem;border:1px solid #333;border-radius:6px;"
"background:#0f3460;color:#eee;margin-bottom:1rem;font-size:1rem}"
"button{width:100%;padding:.7rem;border:none;border-radius:6px;font-size:1rem;"
"cursor:pointer;margin-bottom:.5rem}"
".sb{background:#533483;color:#fff}"
".cb{background:#00ffc8;color:#1a1a2e;font-weight:700}"
"button:hover{opacity:.9}"
"#st{text-align:center;margin-top:1rem;font-size:.9rem}"
".er{color:#ff6b6b}.ok{color:#00ffc8}"
"</style></head><body>"
"<div class=\"c\">"
"<h1>PetPal WiFi Setup</h1>"
"<label for=\"sel\">WiFi Network</label>"
"<select id=\"sel\"><option value=\"\">-- Scan for networks --</option></select>"
"<input type=\"text\" id=\"ssid\" placeholder=\"Or enter SSID manually\">"
"<label for=\"pw\">Password</label>"
"<input type=\"password\" id=\"pw\" placeholder=\"Enter password\">"
"<button class=\"sb\" onclick=\"doScan()\">Scan Networks</button>"
"<button class=\"cb\" onclick=\"doConnect()\">Connect</button>"
"<div id=\"st\"></div></div>"
"<script>"
"function doScan(){"
"document.getElementById('st').innerHTML='Scanning...';"
"fetch('/scan').then(function(r){return r.json()}).then(function(d){"
"var s=document.getElementById('sel');"
"s.innerHTML='<option value=\"\">-- Select network --</option>';"
"d.forEach(function(n){"
"var o=document.createElement('option');o.value=n.ssid;"
"o.textContent=n.ssid+' ('+n.rssi+' dBm)';s.appendChild(o);});"
"document.getElementById('st').innerHTML='Found '+d.length+' networks';"
"}).catch(function(){document.getElementById('st').innerHTML='Scan failed';});}"
"document.getElementById('sel').addEventListener('change',function(){"
"document.getElementById('ssid').value=this.value;});"
"function doConnect(){"
"var ssid=document.getElementById('ssid').value;"
"var pw=document.getElementById('pw').value;"
"if(!ssid){document.getElementById('st').innerHTML='Please enter or select an SSID';return;}"
"document.getElementById('st').innerHTML='Connecting...';"
"fetch('/connect',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},"
"body:'ssid='+encodeURIComponent(ssid)+'&password='+encodeURIComponent(pw)"
"}).then(function(r){return r.json()}).then(function(d){"
"var st=document.getElementById('st');"
"if(d.status==='connected'){st.className='ok';st.innerHTML='Connected! You can close this page.';"
"}else{st.className='er';st.innerHTML=d.message||'Connection failed';}"
"}).catch(function(){document.getElementById('st').innerHTML='Connection failed';});}"
"</script></body></html>";

static esp_err_t root_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_PAGE, strlen(HTML_PAGE));
    return ESP_OK;
}

static esp_err_t scan_handler(httpd_req_t *req)
{
    wifi_scan_config_t scan_cfg = {
        .show_hidden = false,
    };
    esp_err_t ret = esp_wifi_scan_start(&scan_cfg, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "WiFi scan failed: %s", esp_err_to_name(ret));
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    if (ap_count > MAX_SCAN_RESULTS) {
        ap_count = MAX_SCAN_RESULTS;
    }

    wifi_ap_record_t *records = malloc(sizeof(wifi_ap_record_t) * ap_count);
    if (!records) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    esp_wifi_scan_get_ap_records(&ap_count, records);

    char *json = malloc(1024);
    if (!json) {
        free(records);
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    int off = 0;
    off += snprintf(json + off, 1024 - off, "[");
    for (int i = 0; i < ap_count; i++) {
        if (i > 0) {
            off += snprintf(json + off, 1024 - off, ",");
        }
        off += snprintf(json + off, 1024 - off,
                        "{\"ssid\":\"%s\",\"rssi\":%d,\"auth\":%d}",
                        (char *)records[i].ssid, records[i].rssi,
                        records[i].authmode);
    }
    off += snprintf(json + off, 1024 - off, "]");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, off);

    free(records);
    free(json);
    return ESP_OK;
}

static esp_err_t connect_handler(httpd_req_t *req)
{
    char buf[256];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[ret] = '\0';

    char ssid[33]     = {0};
    char password[65] = {0};

    char *ssid_start = strstr(buf, "ssid=");
    char *pass_start = strstr(buf, "password=");

    if (ssid_start) {
        ssid_start += 5;
        char *end = strchr(ssid_start, '&');
        if (end) {
            *end = '\0';
        }
        url_decode(ssid, ssid_start, sizeof(ssid));
    }

    if (pass_start) {
        pass_start += 9;
        char *end = strchr(pass_start, '&');
        if (end) {
            *end = '\0';
        }
        url_decode(password, pass_start, sizeof(password));
    }

    if (strlen(ssid) == 0) {
        const char *resp = "{\"status\":\"error\",\"message\":\"No SSID provided\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }

    strncpy(s_ssid, ssid, sizeof(s_ssid) - 1);
    s_ssid[sizeof(s_ssid) - 1] = '\0';
    strncpy(s_password, password, sizeof(s_password) - 1);
    s_password[sizeof(s_password) - 1] = '\0';

    nvs_handle_t nvs_h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_h) == ESP_OK) {
        nvs_set_str(nvs_h, NVS_KEY_SSID, s_ssid);
        nvs_set_str(nvs_h, NVS_KEY_PASS, s_password);
        nvs_commit(nvs_h);
        nvs_close(nvs_h);
    }

    notify_state_change(WIFI_PROV_STATE_CONNECTING);

    wifi_config_t sta_cfg = {0};
    strncpy((char *)sta_cfg.sta.ssid, s_ssid, sizeof(sta_cfg.sta.ssid) - 1);
    strncpy((char *)sta_cfg.sta.password, s_password,
            sizeof(sta_cfg.sta.password) - 1);
    esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);

    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    esp_err_t conn_ret = esp_wifi_connect();
    if (conn_ret != ESP_OK) {
        notify_state_change(WIFI_PROV_STATE_FAILED);
        const char *resp = "{\"status\":\"error\",\"message\":\"Connection failed\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdTRUE, pdFALSE,
                                           pdMS_TO_TICKS(10000));

    const char *resp;
    httpd_resp_set_type(req, "application/json");
    if (bits & WIFI_CONNECTED_BIT) {
        notify_state_change(WIFI_PROV_STATE_CONNECTED);
        resp = "{\"status\":\"connected\",\"message\":\"Connected successfully\"}";
    } else {
        notify_state_change(WIFI_PROV_STATE_FAILED);
        resp = "{\"status\":\"error\",\"message\":\"Connection failed\"}";
    }
    httpd_resp_send(req, resp, strlen(resp));
    return ESP_OK;
}

esp_err_t wifi_prov_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    nvs_handle_t nvs_h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_h) == ESP_OK) {
        size_t len = sizeof(s_ssid);
        nvs_get_str(nvs_h, NVS_KEY_SSID, s_ssid, &len);
        len = sizeof(s_password);
        nvs_get_str(nvs_h, NVS_KEY_PASS, s_password, &len);
        nvs_close(nvs_h);
    }

    s_state = WIFI_PROV_STATE_IDLE;
    ESP_LOGI(TAG, "WiFi provisioning initialized");
    return ESP_OK;
}

esp_err_t wifi_prov_start(void)
{
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));

    wifi_config_t ap_cfg = {
        .ap = {
            .ssid           = "PetPal-Setup",
            .ssid_len       = strlen("PetPal-Setup"),
            .channel        = 1,
            .authmode       = WIFI_AUTH_OPEN,
            .max_connection = 4,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set("petpal"));
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 8;
    esp_err_t ret = httpd_start(&s_server, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server: %s", esp_err_to_name(ret));
        return ret;
    }

    const httpd_uri_t root_uri = {
        .uri      = "/",
        .method   = HTTP_GET,
        .handler  = root_handler,
        .user_ctx = NULL,
    };
    httpd_register_uri_handler(s_server, &root_uri);

    const httpd_uri_t scan_uri = {
        .uri      = "/scan",
        .method   = HTTP_GET,
        .handler  = scan_handler,
        .user_ctx = NULL,
    };
    httpd_register_uri_handler(s_server, &scan_uri);

    const httpd_uri_t connect_uri = {
        .uri      = "/connect",
        .method   = HTTP_POST,
        .handler  = connect_handler,
        .user_ctx = NULL,
    };
    httpd_register_uri_handler(s_server, &connect_uri);

    notify_state_change(WIFI_PROV_STATE_AP_ACTIVE);
    ESP_LOGI(TAG, "WiFi provisioning started, AP SSID: PetPal-Setup");
    return ESP_OK;
}

wifi_prov_state_t wifi_prov_get_state(void)
{
    return s_state;
}

void wifi_prov_set_callback(wifi_prov_cb_t cb)
{
    s_callback = cb;
}

esp_err_t wifi_prov_get_ssid(char *buf, size_t len)
{
    if (!buf || len == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    strncpy(buf, s_ssid, len - 1);
    buf[len - 1] = '\0';
    return ESP_OK;
}
