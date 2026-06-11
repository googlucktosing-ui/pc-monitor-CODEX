#include "app_weather.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "cJSON.h"
#include "app_config.h"
#include "app_state.h"
#include "app_wifi.h"

#define WEATHER_BUFFER_SIZE 2048

static const char *TAG = "weather";

typedef struct {
    char data[WEATHER_BUFFER_SIZE];
    int len;
} weather_http_buffer_t;

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    weather_http_buffer_t *buf = (weather_http_buffer_t *)evt->user_data;

    if (evt->event_id == HTTP_EVENT_ON_DATA && buf && evt->data_len > 0) {
        int copy_len = evt->data_len;
        if (buf->len + copy_len >= WEATHER_BUFFER_SIZE) {
            copy_len = WEATHER_BUFFER_SIZE - buf->len - 1;
        }
        if (copy_len > 0) {
            memcpy(buf->data + buf->len, evt->data, copy_len);
            buf->len += copy_len;
            buf->data[buf->len] = '\0';
        }
    }
    return ESP_OK;
}

static const char *weather_text_from_code(int code)
{
    if (code == 0) return "晴";
    if (code == 1 || code == 2) return "多云";
    if (code == 3) return "阴";
    if (code == 45 || code == 48) return "雾";
    if ((code >= 51 && code <= 57) || code == 61 || code == 80) return "小雨";
    if (code == 63 || code == 81) return "中雨";
    if (code == 65 || code == 82) return "大雨";
    if (code >= 66 && code <= 67) return "冻雨";
    if ((code >= 71 && code <= 77) || code == 85) return "小雪";
    if (code == 86) return "大雪";
    if (code >= 95 && code <= 99) return "雷雨";
    return "多云";
}

static int weather_code_from_text(const char *text)
{
    if (!text) return -1;
    if (strstr(text, "雷")) return 95;
    if (strstr(text, "雪")) return 71;
    if (strstr(text, "雨")) return 61;
    if (strstr(text, "雾") || strstr(text, "霾")) return 45;
    if (strstr(text, "阴")) return 3;
    if (strstr(text, "云")) return 2;
    if (strstr(text, "晴")) return 0;
    return -1;
}

static const char *air_quality_text_from_pm25(int pm25)
{
    if (pm25 <= 35) return "优";
    if (pm25 <= 75) return "良";
    if (pm25 <= 115) return "轻度";
    if (pm25 <= 150) return "中度";
    if (pm25 <= 250) return "重度";
    return "严重";
}

static bool parse_open_meteo_weather(const char *json)
{
    bool ok = false;
    cJSON *root = cJSON_Parse(json);
    if (!root) {
        ESP_LOGW(TAG, "Invalid Open-Meteo JSON");
        return false;
    }

    cJSON *current = cJSON_GetObjectItem(root, "current");
    cJSON *temp = current ? cJSON_GetObjectItem(current, "temperature_2m") : NULL;
    cJSON *humidity = current ? cJSON_GetObjectItem(current, "relative_humidity_2m") : NULL;
    cJSON *code = current ? cJSON_GetObjectItem(current, "weather_code") : NULL;

    if (cJSON_IsNumber(temp) && cJSON_IsNumber(code)) {
        int t = (int)(temp->valuedouble + (temp->valuedouble >= 0 ? 0.5 : -0.5));
        int h = cJSON_IsNumber(humidity) ? (int)(humidity->valuedouble + 0.5) : -1;
        const char *weather = weather_text_from_code((int)code->valuedouble);
        app_state_set_weather(APP_WEATHER_CITY_NAME, weather, t, h, (int)code->valuedouble, true);
        ESP_LOGI(TAG, "weather %s %s %dC hum=%d%% code=%d",
                 APP_WEATHER_CITY_NAME, weather, t, h, (int)code->valuedouble);
        ok = true;
    } else {
        ESP_LOGW(TAG, "Open-Meteo JSON missing fields");
    }

    cJSON_Delete(root);
    return ok;
}

static bool parse_seniverse_weather(const char *json)
{
    bool ok = false;
    cJSON *root = cJSON_Parse(json);
    if (!root) {
        ESP_LOGW(TAG, "Invalid Seniverse JSON");
        return false;
    }

    cJSON *results = cJSON_GetObjectItem(root, "results");
    cJSON *first = cJSON_IsArray(results) ? cJSON_GetArrayItem(results, 0) : NULL;
    cJSON *location = first ? cJSON_GetObjectItem(first, "location") : NULL;
    cJSON *now = first ? cJSON_GetObjectItem(first, "now") : NULL;
    cJSON *city = location ? cJSON_GetObjectItem(location, "name") : NULL;
    cJSON *text = now ? cJSON_GetObjectItem(now, "text") : NULL;
    cJSON *temp = now ? cJSON_GetObjectItem(now, "temperature") : NULL;
    cJSON *humidity = now ? cJSON_GetObjectItem(now, "humidity") : NULL;

    if (cJSON_IsString(city) && cJSON_IsString(text) && cJSON_IsString(temp)) {
        int h = cJSON_IsString(humidity) ? atoi(humidity->valuestring) : -1;
        app_state_set_weather(city->valuestring, text->valuestring, atoi(temp->valuestring),
                              h, weather_code_from_text(text->valuestring), true);
        ESP_LOGI(TAG, "weather %s %s %sC hum=%d%%", city->valuestring, text->valuestring, temp->valuestring, h);
        ok = true;
    } else {
        ESP_LOGW(TAG, "Weather JSON missing fields");
    }

    cJSON_Delete(root);
    return ok;
}

static bool parse_open_meteo_air_quality(const char *json)
{
    bool ok = false;
    cJSON *root = cJSON_Parse(json);
    if (!root) {
        ESP_LOGW(TAG, "Invalid Open-Meteo air quality JSON");
        return false;
    }

    cJSON *current = cJSON_GetObjectItem(root, "current");
    cJSON *pm25 = current ? cJSON_GetObjectItem(current, "pm2_5") : NULL;
    cJSON *aqi = current ? cJSON_GetObjectItem(current, "us_aqi") : NULL;

    if (cJSON_IsNumber(pm25)) {
        int pm25_value = (int)(pm25->valuedouble + 0.5);
        int aqi_value = cJSON_IsNumber(aqi) ? (int)(aqi->valuedouble + 0.5) : 0;
        const char *quality = air_quality_text_from_pm25(pm25_value);
        app_state_set_air_quality(pm25_value, aqi_value, quality, true);
        ESP_LOGI(TAG, "air quality PM2.5=%d AQI=%d quality=%s", pm25_value, aqi_value, quality);
        ok = true;
    } else {
        ESP_LOGW(TAG, "Open-Meteo air quality JSON missing PM2.5");
    }

    cJSON_Delete(root);
    return ok;
}

static bool fetch_url(const char *url, weather_http_buffer_t *buffer)
{
    if (!app_wifi_wait_connected(15000)) {
        ESP_LOGW(TAG, "No WiFi for weather");
        return false;
    }

    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .user_data = buffer,
        .timeout_ms = 10000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        return false;
    }

    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK || status < 200 || status >= 300) {
        ESP_LOGW(TAG, "Weather request failed err=%s status=%d", esp_err_to_name(err), status);
        return false;
    }

    return true;
}

static bool fetch_weather_once(void)
{
    char url[256];
    snprintf(
        url,
        sizeof(url),
        "http://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,relative_humidity_2m,weather_code&timezone=Asia%%2FShanghai",
        APP_WEATHER_LATITUDE,
        APP_WEATHER_LONGITUDE
    );

    weather_http_buffer_t buffer = { 0 };
    if (!fetch_url(url, &buffer)) {
        return false;
    }

    if (parse_open_meteo_weather(buffer.data)) {
        return true;
    }

    return parse_seniverse_weather(buffer.data);
}

static bool fetch_air_quality_once(void)
{
    char url[256];
    snprintf(
        url,
        sizeof(url),
        "http://air-quality-api.open-meteo.com/v1/air-quality?latitude=%s&longitude=%s&current=pm2_5,us_aqi&timezone=Asia%%2FShanghai",
        APP_WEATHER_LATITUDE,
        APP_WEATHER_LONGITUDE
    );

    weather_http_buffer_t buffer = { 0 };
    if (!fetch_url(url, &buffer)) {
        return false;
    }

    return parse_open_meteo_air_quality(buffer.data);
}

static void weather_task(void *arg)
{
    (void)arg;
    app_state_set_weather(APP_WEATHER_CITY_NAME, "--", 0, -1, -1, false);

    while (1) {
        bool ok = fetch_weather_once();
        bool aq_ok = fetch_air_quality_once();
        if (!aq_ok) {
            app_state_set_air_quality(0, 0, "--", false);
        }
        if (!ok) {
        }
        vTaskDelay(pdMS_TO_TICKS(APP_WEATHER_PERIOD_MS));
    }
}

void app_weather_start(void)
{
    xTaskCreatePinnedToCore(weather_task, "weather_task", 6144, NULL, 3, NULL, 0);
}

