#include "shell.h"
#include "terminal.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "nvs.h"

#include <string.h>
#include <stdlib.h>
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/err.h"
#include "lwip/inet.h"
#include "driver/uart.h"

static const char *TAG = "shell_svc";

#define SHELL_UART_NUM     UART_NUM_0
#define SHELL_UART_TX_PIN  43
#define SHELL_UART_RX_PIN  44
#define SHELL_UART_BUF_SZ  2048
#define SHELL_TCP_BUF_SZ   2048
#define SHELL_TASK_STACK   8192
#define SHELL_TASK_PRIO    5

static shell_mode_t s_mode = SHELL_MODE_LOCAL;
static shell_output_cb_t s_output_cb = NULL;
static int s_tcp_sock = -1;
static TaskHandle_t s_rx_task = NULL;
static SemaphoreHandle_t s_write_mutex = NULL;
static volatile bool s_running = false;
static char s_tcp_host[64] = {0};
static uint16_t s_tcp_port = 0;

/* ---- Local shell builtins ---- */

static const char *BUILTIN_HELP =
    "PetPal Shell v1.0\r\n"
    "Builtins: help, clear, echo, whoami, date, uptime, connect <host> <port>, disconnect\r\n"
    "Type commands to run on connected host.\r\n";

static void handle_local_command(const char *cmd)
{
    if (strncmp(cmd, "help", 4) == 0) {
        shell_write_output(BUILTIN_HELP, strlen(BUILTIN_HELP));
    } else if (strncmp(cmd, "clear", 5) == 0) {
        terminal_clear();
    } else if (strncmp(cmd, "echo ", 5) == 0) {
        shell_write_output(cmd + 5, strlen(cmd + 5));
        shell_write_output("\r\n", 2);
    } else if (strncmp(cmd, "whoami", 6) == 0) {
        shell_write_output("petpal@esp32s3\r\n", 16);
    } else if (strncmp(cmd, "date", 4) == 0) {
        time_t now;
        time(&now);
        struct tm t;
        localtime_r(&now, &t);
        char buf[64];
        snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d\r\n",
                 t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                 t.tm_hour, t.tm_min, t.tm_sec);
        shell_write_output(buf, strlen(buf));
    } else if (strncmp(cmd, "uptime", 6) == 0) {
        int64_t us = esp_timer_get_time();
        int sec = us / 1000000;
        int min = sec / 60;
        int hr = min / 60;
        char buf[64];
        snprintf(buf, sizeof(buf), "%02d:%02d:%02d uptime\r\n", hr, min % 60, sec % 60);
        shell_write_output(buf, strlen(buf));
    } else if (strncmp(cmd, "connect ", 8) == 0) {
        char host[64] = {0};
        int port = 0;
        if (sscanf(cmd + 8, "%63s %d", host, &port) >= 1) {
            if (port == 0) port = 2323;
            esp_err_t ret = shell_tcp_connect(host, (uint16_t)port);
            if (ret == ESP_OK) {
                shell_write_output("Connected.\r\n", 12);
            } else {
                shell_write_output("Connection failed.\r\n", 19);
            }
        }
    } else if (strncmp(cmd, "disconnect", 10) == 0) {
        shell_tcp_disconnect();
        shell_write_output("Disconnected.\r\n", 14);
    } else if (strlen(cmd) > 0) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Unknown command: %s\r\n", cmd);
        shell_write_output(buf, strlen(buf));
    }
}

/* ---- TCP bridge ---- */

static void tcp_rx_task(void *arg)
{
    (void)arg;
    char buf[SHELL_TCP_BUF_SZ];

    ESP_LOGI(TAG, "TCP RX task started, sock=%d", s_tcp_sock);

    while (s_running && s_tcp_sock >= 0) {
        int len = recv(s_tcp_sock, buf, sizeof(buf) - 1, 0);
        if (len > 0) {
            buf[len] = '\0';
            shell_write_output(buf, len);
        } else if (len == 0) {
            ESP_LOGI(TAG, "TCP connection closed");
            break;
        } else {
            ESP_LOGW(TAG, "TCP recv error: %d", errno);
            break;
        }
    }

    s_running = false;
    vTaskDelete(NULL);
}

/* ---- UART bridge ---- */

static void uart_rx_task(void *arg)
{
    (void)arg;
    char buf[SHELL_UART_BUF_SZ];

    ESP_LOGI(TAG, "UART RX task started");

    while (s_running) {
        int len = uart_read_bytes(SHELL_UART_NUM, (uint8_t *)buf, sizeof(buf) - 1,
                                  pdMS_TO_TICKS(100));
        if (len > 0) {
            buf[len] = '\0';
            shell_write_output(buf, len);
        }
    }

    vTaskDelete(NULL);
}

/* ---- Public API ---- */

static void write_output_internal(const char *data, size_t len)
{
    if (s_output_cb) {
        s_output_cb(data, len);
    }
}

void shell_write_output(const char *data, size_t len)
{
    write_output_internal(data, len);
}

esp_err_t shell_init(shell_mode_t mode)
{
    s_mode = mode;
    s_write_mutex = xSemaphoreCreateMutex();
    s_running = false;

    if (mode == SHELL_MODE_UART) {
        uart_config_t uart_cfg = {
            .baud_rate = 115200,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_DEFAULT,
        };
        esp_err_t ret = uart_param_config(SHELL_UART_NUM, &uart_cfg);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "UART config failed: %s", esp_err_to_name(ret));
            return ret;
        }
        ret = uart_set_pin(SHELL_UART_NUM, SHELL_UART_TX_PIN, SHELL_UART_RX_PIN,
                           UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "UART pin config failed (using defaults): %s", esp_err_to_name(ret));
        }
        ret = uart_driver_install(SHELL_UART_NUM, SHELL_UART_BUF_SZ * 2, 0, 0, NULL, 0);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "UART driver install failed: %s", esp_err_to_name(ret));
            return ret;
        }
    }

    ESP_LOGI(TAG, "Shell initialized in mode %d", mode);
    return ESP_OK;
}

esp_err_t shell_start(void)
{
    if (s_running) return ESP_OK;

    s_running = true;

    if (s_mode == SHELL_MODE_UART) {
        xTaskCreate(uart_rx_task, "shell_uart", SHELL_TASK_STACK, NULL,
                    SHELL_TASK_PRIO, &s_rx_task);
    } else if (s_mode == SHELL_MODE_TCP && s_tcp_sock >= 0) {
        xTaskCreate(tcp_rx_task, "shell_tcp", SHELL_TASK_STACK, NULL,
                    SHELL_TASK_PRIO, &s_rx_task);
    }

    ESP_LOGI(TAG, "Shell started");
    return ESP_OK;
}

esp_err_t shell_stop(void)
{
    s_running = false;
    if (s_rx_task) {
        vTaskDelay(pdMS_TO_TICKS(200));
        s_rx_task = NULL;
    }
    if (s_tcp_sock >= 0) {
        close(s_tcp_sock);
        s_tcp_sock = -1;
    }
    ESP_LOGI(TAG, "Shell stopped");
    return ESP_OK;
}

esp_err_t shell_write_input(const char *data, size_t len)
{
    if (!s_running) return ESP_ERR_INVALID_STATE;

    if (s_tcp_sock >= 0) {
        xSemaphoreTake(s_write_mutex, portMAX_DELAY);
        int sent = send(s_tcp_sock, data, len, 0);
        xSemaphoreGive(s_write_mutex);
        if (sent < 0) {
            ESP_LOGW(TAG, "TCP send failed");
            return ESP_FAIL;
        }
        return ESP_OK;
    }

    if (s_mode == SHELL_MODE_UART) {
        uart_write_bytes(SHELL_UART_NUM, data, len);
        return ESP_OK;
    }

    /* Local mode: process command */
    if (data[len - 1] == '\n' || data[len - 1] == '\r') {
        /* Just handle complete lines */
    }

    return ESP_OK;
}

esp_err_t shell_send_command(const char *cmd)
{
    if (s_tcp_sock >= 0) {
        char buf[256];
        int n = snprintf(buf, sizeof(buf), "%s\r\n", cmd);
        return shell_write_input(buf, n);
    }
    /* Local mode */
    handle_local_command(cmd);
    return ESP_OK;
}

void shell_set_output_callback(shell_output_cb_t cb)
{
    s_output_cb = cb;
}

shell_mode_t shell_get_mode(void)
{
    return s_mode;
}

esp_err_t shell_tcp_connect(const char *host, uint16_t port)
{
    if (s_tcp_sock >= 0) {
        close(s_tcp_sock);
        s_tcp_sock = -1;
    }

    struct addrinfo hints = {
        .ai_family = AF_INET,
        .ai_socktype = SOCK_STREAM,
    };
    struct addrinfo *result = NULL;

    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%d", port);

    int err = getaddrinfo(host, port_str, &hints, &result);
    if (err != 0 || !result) {
        ESP_LOGE(TAG, "DNS lookup failed for %s: %d", host, err);
        return ESP_FAIL;
    }

    s_tcp_sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (s_tcp_sock < 0) {
        ESP_LOGE(TAG, "Socket create failed");
        freeaddrinfo(result);
        return ESP_FAIL;
    }

    err = connect(s_tcp_sock, result->ai_addr, result->ai_addrlen);
    freeaddrinfo(result);
    if (err != 0) {
        ESP_LOGE(TAG, "Connect to %s:%d failed: %d", host, port, err);
        close(s_tcp_sock);
        s_tcp_sock = -1;
        return ESP_FAIL;
    }

    strncpy(s_tcp_host, host, sizeof(s_tcp_host) - 1);
    s_tcp_port = port;
    s_mode = SHELL_MODE_TCP;

    ESP_LOGI(TAG, "Connected to %s:%d", host, port);

    /* Auto-start RX task */
    if (!s_running) {
        shell_start();
    }

    return ESP_OK;
}

esp_err_t shell_tcp_disconnect(void)
{
    if (s_tcp_sock >= 0) {
        close(s_tcp_sock);
        s_tcp_sock = -1;
    }
    s_mode = SHELL_MODE_LOCAL;
    ESP_LOGI(TAG, "TCP disconnected");
    return ESP_OK;
}
