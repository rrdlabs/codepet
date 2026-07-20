#include "email_svc.h"
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/ssl.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/error.h"
#include "mbedtls/x509_crt.h"
#include <stdio.h>

static const char *TAG = "email_svc";

static char s_server[128];
static int s_port = 993;
static char s_user[128];
static char s_pass[128];
static bool s_configured = false;

esp_err_t email_svc_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("api_keys", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return ESP_OK;
    }

    size_t len = sizeof(s_server);
    if (nvs_get_str(h, "imap_server", s_server, &len) != ESP_OK) {
        ESP_LOGW(TAG, "IMAP server not configured");
        nvs_close(h);
        return ESP_OK;
    }

    int32_t port = s_port;
    nvs_get_i32(h, "imap_port", &port);
    s_port = (int)port;

    len = sizeof(s_user);
    if (nvs_get_str(h, "imap_user", s_user, &len) != ESP_OK) {
        ESP_LOGW(TAG, "IMAP user not configured");
        nvs_close(h);
        return ESP_OK;
    }

    len = sizeof(s_pass);
    if (nvs_get_str(h, "imap_pass", s_pass, &len) != ESP_OK) {
        ESP_LOGW(TAG, "IMAP password not configured");
        nvs_close(h);
        return ESP_OK;
    }
    nvs_close(h);

    s_configured = true;
    ESP_LOGI(TAG, "IMAP configured: %s:%d", s_server, s_port);
    return ESP_OK;
}

static int imap_send_recv(mbedtls_ssl_context *ssl, const char *cmd, char *resp, size_t resp_size)
{
    int ret = mbedtls_ssl_write(ssl, (const unsigned char *)cmd, strlen(cmd));
    if (ret < 0) {
        ESP_LOGE(TAG, "SSL write failed: -0x%04x", -ret);
        return ret;
    }

    /* Read until we get a tagged response (line starting with 'a' followed by OK/NO/BAD) */
    size_t total = 0;
    char line_buf[1024];
    int line_pos = 0;
    resp[0] = '\0';

    while (total < resp_size - 1) {
        unsigned char c;
        ret = mbedtls_ssl_read(ssl, &c, 1);
        if (ret <= 0) {
            break;
        }

        if (line_pos < (int)sizeof(line_buf) - 1) {
            line_buf[line_pos++] = (char)c;
        }

        if (c == '\n') {
            line_buf[line_pos] = '\0';

            /* Copy line to response */
            size_t line_len = line_pos;
            if (total + line_len < resp_size) {
                memcpy(resp + total, line_buf, line_len);
                total += line_len;
                resp[total] = '\0';
            }

            /* Check if this is a tagged response */
            if (line_pos >= 4 && line_buf[0] == 'a' && line_buf[1] >= '0' && line_buf[1] <= '9') {
                if (strstr(line_buf, "OK") || strstr(line_buf, "NO") || strstr(line_buf, "BAD")) {
                    break;
                }
            }

            line_pos = 0;
        }
    }

    return (int)total;
}

esp_err_t email_svc_check(uint32_t *unread_count)
{
    *unread_count = 0;
    if (!s_configured) {
        return ESP_OK;
    }

    mbedtls_net_context server_fd;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context ctr_drbg;

    const char *pers = "email_svc";
    int ret;

    mbedtls_net_init(&server_fd);
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&ctr_drbg);

    ret = mbedtls_ctr_drbg_seed(&ctr_drbg, mbedtls_entropy_func, &entropy,
                                (const unsigned char *)pers, strlen(pers));
    if (ret != 0) {
        ESP_LOGE(TAG, "DRBG seed failed: -0x%04x", -ret);
        goto cleanup;
    }

    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%d", s_port);
    ret = mbedtls_net_connect(&server_fd, s_server, port_str, MBEDTLS_NET_PROTO_TCP);
    if (ret != 0) {
        ESP_LOGE(TAG, "TCP connect failed: -0x%04x", -ret);
        goto cleanup;
    }

    ret = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT,
                                      MBEDTLS_SSL_TRANSPORT_STREAM,
                                      MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret != 0) {
        ESP_LOGE(TAG, "SSL config failed: -0x%04x", -ret);
        goto cleanup;
    }

    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &ctr_drbg);
    /* Allow self-signed certs for IMAP servers */
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_NONE);

    ret = mbedtls_ssl_setup(&ssl, &conf);
    if (ret != 0) {
        ESP_LOGE(TAG, "SSL setup failed: -0x%04x", -ret);
        goto cleanup;
    }

    mbedtls_ssl_set_hostname(&ssl, s_server);
    mbedtls_ssl_set_bio(&ssl, &server_fd, mbedtls_net_send, mbedtls_net_recv, NULL);

    while ((ret = mbedtls_ssl_handshake(&ssl)) != 0) {
        if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
            ESP_LOGE(TAG, "TLS handshake failed: -0x%04x", -ret);
            goto cleanup;
        }
    }

    {
        char resp[4096];

        /* Read server greeting */
        unsigned char buf[512];
        int n = mbedtls_ssl_read(&ssl, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            ESP_LOGI(TAG, "Server: %s", (char *)buf);
        }

        /* LOGIN */
        char cmd[512];
        snprintf(cmd, sizeof(cmd), "a001 LOGIN %s %s\r\n", s_user, s_pass);
        imap_send_recv(&ssl, cmd, resp, sizeof(resp));
        ESP_LOGI(TAG, "LOGIN response received");

        /* SELECT INBOX */
        imap_send_recv(&ssl, "a002 SELECT INBOX\r\n", resp, sizeof(resp));
        ESP_LOGI(TAG, "SELECT response received");

        /* Parse * N EXISTS */
        char *exists = strstr(resp, "* ");
        while (exists) {
            char *num_start = exists + 2;
            char *num_end = strstr(num_start, " EXISTS");
            if (num_end) {
                *num_end = '\0';
                ESP_LOGI(TAG, "Total messages: %s", num_start);
                break;
            }
            exists = strstr(num_start, "* ");
        }

        /* SEARCH UNSEEN */
        imap_send_recv(&ssl, "a003 SEARCH UNSEEN\r\n", resp, sizeof(resp));
        ESP_LOGI(TAG, "SEARCH response received");

        /* Parse * SEARCH n1 n2 ... */
        char *search = strstr(resp, "* SEARCH");
        if (search) {
            search += 9; /* skip "* SEARCH " */
            uint32_t count = 0;
            /* Count space-separated tokens (each is a message sequence number) */
            while (*search && *search != '\r' && *search != '\n') {
                /* Skip leading spaces */
                while (*search == ' ') {
                    search++;
                }
                if (*search >= '0' && *search <= '9') {
                    count++;
                    /* Skip over the number */
                    while (*search >= '0' && *search <= '9') {
                        search++;
                    }
                } else {
                    break;
                }
            }
            *unread_count = count;
            ESP_LOGI(TAG, "Unread messages: %lu", (unsigned long)count);
        }

        /* LOGOUT */
        imap_send_recv(&ssl, "a004 LOGOUT\r\n", resp, sizeof(resp));
    }

cleanup:
    mbedtls_ssl_close_notify(&ssl);
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&conf);
    mbedtls_ctr_drbg_free(&ctr_drbg);
    mbedtls_entropy_free(&entropy);
    mbedtls_net_free(&server_fd);

    return ESP_OK;
}
