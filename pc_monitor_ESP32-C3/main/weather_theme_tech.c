#include "weather_theme_tech.h"

#include "app_state.h"
#include "esp_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "weather_theme_tech/ui.h"

static const char *TAG = "TechWeather";
static bool s_created = false;

typedef enum {
    WEATHER_ICON_SUNNY,
    WEATHER_ICON_PARTLY_CLOUDY,
    WEATHER_ICON_CLOUDY,
    WEATHER_ICON_RAIN,
    WEATHER_ICON_SNOW,
    WEATHER_ICON_FOG,
    WEATHER_ICON_THUNDER
} weather_icon_kind_t;

static inline void safe_label_set_text(lv_obj_t *label, const char *text)
{
    if (label && text) lv_label_set_text(label, text);
}

static void set_obj_visible(lv_obj_t *obj, bool visible)
{
    if (!obj) return;
    if (visible) lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void set_group_visible(lv_obj_t **objs, size_t count, bool visible)
{
    for (size_t i = 0; i < count; ++i) set_obj_visible(objs[i], visible);
}

static void set_sun_visible(bool visible)
{
    lv_obj_t *sun[] = {
        tech_ui_weather_sun_core,
        tech_ui_weather_sun_ray_top,
        tech_ui_weather_sun_ray_left,
        tech_ui_weather_sun_ray_right,
    };
    set_group_visible(sun, sizeof(sun) / sizeof(sun[0]), visible);
}

static weather_icon_kind_t weather_icon_from_state(const app_state_t *st)
{
    int code = st ? st->weather_code : -1;

    if (code == 0) return WEATHER_ICON_SUNNY;
    if (code == 1 || code == 2) return WEATHER_ICON_PARTLY_CLOUDY;
    if (code == 3) return WEATHER_ICON_CLOUDY;
    if (code == 45 || code == 48) return WEATHER_ICON_FOG;
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return WEATHER_ICON_RAIN;
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return WEATHER_ICON_SNOW;
    if (code >= 95 && code <= 99) return WEATHER_ICON_THUNDER;

    const char *text = st ? st->weather_text : NULL;
    if (text) {
        if (strstr(text, "雷")) return WEATHER_ICON_THUNDER;
        if (strstr(text, "雪")) return WEATHER_ICON_SNOW;
        if (strstr(text, "雨")) return WEATHER_ICON_RAIN;
        if (strstr(text, "雾") || strstr(text, "霾")) return WEATHER_ICON_FOG;
        if (strstr(text, "阴")) return WEATHER_ICON_CLOUDY;
        if (strstr(text, "云")) return WEATHER_ICON_PARTLY_CLOUDY;
        if (strstr(text, "晴")) return WEATHER_ICON_SUNNY;
    }
    return WEATHER_ICON_PARTLY_CLOUDY;
}

static void weather_icon_apply(weather_icon_kind_t kind)
{
    lv_obj_t *clouds[] = {
        tech_ui_weather_cloud_l,
        tech_ui_weather_cloud_m,
        tech_ui_weather_cloud_r,
        tech_ui_weather_cloud_base,
    };
    lv_obj_t *rain[] = {
        tech_ui_weather_rain_1,
        tech_ui_weather_rain_2,
        tech_ui_weather_rain_3,
    };
    lv_obj_t *snow[] = {
        tech_ui_weather_snow_1,
        tech_ui_weather_snow_2,
        tech_ui_weather_snow_3,
    };
    lv_obj_t *fog[] = {
        tech_ui_weather_fog_1,
        tech_ui_weather_fog_2,
    };

    set_sun_visible(false);
    set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), false);
    set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), false);
    set_group_visible(snow, sizeof(snow) / sizeof(snow[0]), false);
    set_group_visible(fog, sizeof(fog) / sizeof(fog[0]), false);
    set_obj_visible(tech_ui_weather_lightning, false);

    switch (kind) {
    case WEATHER_ICON_SUNNY:
        set_sun_visible(true);
        break;
    case WEATHER_ICON_PARTLY_CLOUDY:
        set_sun_visible(true);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        break;
    case WEATHER_ICON_CLOUDY:
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        break;
    case WEATHER_ICON_RAIN:
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), true);
        break;
    case WEATHER_ICON_SNOW:
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(snow, sizeof(snow) / sizeof(snow[0]), true);
        break;
    case WEATHER_ICON_FOG:
        set_group_visible(fog, sizeof(fog) / sizeof(fog[0]), true);
        break;
    case WEATHER_ICON_THUNDER:
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), true);
        set_obj_visible(tech_ui_weather_lightning, true);
        break;
    }
}

static int clamp_int(int value, int min, int max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

static void set_bar_fraction(lv_obj_t *bar, lv_obj_t *bg, int value, int max)
{
    if (!bar || max <= 0) return;
    int full_width = bg ? lv_obj_get_width(bg) : lv_obj_get_width(bar);
    if (full_width <= 0) full_width = 92;
    int width = (clamp_int(value, 0, max) * full_width) / max;
    lv_obj_set_width(bar, clamp_int(width, 0, full_width));
}

static uint32_t air_quality_color(const char *quality)
{
    if (!quality) return 0x5BD23A;
    if (strcmp(quality, "优") == 0) return 0x5BD23A;
    if (strcmp(quality, "良") == 0) return 0xCDBB2E;
    if (strcmp(quality, "轻度") == 0) return 0xFF9F0A;
    if (strcmp(quality, "中度") == 0) return 0xFF453A;
    if (strcmp(quality, "重度") == 0) return 0xA241FF;
    if (strcmp(quality, "严重") == 0) return 0x7A1F1F;
    return 0x5BD23A;
}

static void refresh_clock_text(const app_state_t *st)
{
    if (!st || !st->time_valid) return;

    char hour[3] = "--";
    char minute[3] = "--";
    if (strlen(st->time_text) >= 5) {
        hour[0] = st->time_text[0];
        hour[1] = st->time_text[1];
        hour[2] = '\0';
        minute[0] = st->time_text[3];
        minute[1] = st->time_text[4];
        minute[2] = '\0';
    }

    safe_label_set_text(tech_ui_label_hour, hour);
    safe_label_set_text(tech_ui_label_minute, minute);
    char second[3] = "00";
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    snprintf(second, sizeof(second), "%02d", timeinfo.tm_sec);
    safe_label_set_text(tech_ui_label_second, second);
    safe_label_set_text(tech_ui_label_date, st->date);
    safe_label_set_text(tech_ui_label_week, st->weekday);
}

static void refresh_weather_text(const app_state_t *st)
{
    if (!st || !st->weather_valid) return;

    char buf[24];
    safe_label_set_text(tech_ui_label_city, st->city);
    weather_icon_apply(weather_icon_from_state(st));

    snprintf(buf, sizeof(buf), "%d℃", st->outdoor_temp);
    safe_label_set_text(tech_ui_labeloutdoortempvalue, buf);
    set_bar_fraction(tech_ui_bar_outdoor_temp_value, tech_ui_bar_outdoor_temp_bg, st->outdoor_temp, 50);

    if (st->outdoor_hum >= 0) {
        snprintf(buf, sizeof(buf), "%d%%", st->outdoor_hum);
        safe_label_set_text(tech_ui_labeloutdoorhumivalue, buf);
        set_bar_fraction(tech_ui_bar_outdoor_humi_value, tech_ui_bar_outdoor_humi_bg, st->outdoor_hum, 100);
    }
}

static void refresh_air_quality(const app_state_t *st)
{
    if (!st || !st->air_quality_valid) return;

    char buf[16];
    snprintf(buf, sizeof(buf), "%d", st->pm25);
    safe_label_set_text(tech_ui_label_pm25_title, "PM2.5");
    safe_label_set_text(tech_ui_label_pm25_value, buf);
    safe_label_set_text(tech_ui_label_air_quality, st->air_quality_text);

    uint32_t color = air_quality_color(st->air_quality_text);
    if (tech_ui_panel_air_quality) {
        lv_obj_set_style_bg_color(tech_ui_panel_air_quality, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(tech_ui_panel_air_quality, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void refresh_sensor_cards(const app_state_t *st)
{
    if (!st || !st->sensor_valid) return;

    char buf[24];
    snprintf(buf, sizeof(buf), "%d.%d℃", st->indoor_temp_x10 / 10, abs(st->indoor_temp_x10 % 10));
    safe_label_set_text(tech_ui_labelindoortempvalue, buf);
    set_bar_fraction(tech_ui_bar_indoor_temp_value, tech_ui_bar_indoor_temp_bg, st->indoor_temp_x10, 500);

    snprintf(buf, sizeof(buf), "%d%%", st->indoor_hum);
    safe_label_set_text(tech_ui_labelindoorhumivalue, buf);
    set_bar_fraction(tech_ui_bar_indoor_humi_value, tech_ui_bar_indoor_humi_bg, st->indoor_hum, 100);
}

void weather_theme_tech_create(lv_obj_t *parent)
{
    if (s_created) return;

    lv_obj_t *target = parent ? parent : lv_scr_act();
    if (!target) {
        ESP_LOGE(TAG, "No target parent");
        return;
    }

    tech_ui_Screen1 = target;
    tech_ui_Screen1_screen_init();
    if (!tech_ui____initial_actions0) {
        tech_ui____initial_actions0 = lv_obj_create(NULL);
    }
    s_created = true;
    ESP_LOGI(TAG, "Tech weather created");
}

void weather_theme_tech_destroy(void)
{
    if (!s_created) return;

    if (tech_ui____initial_actions0) {
        lv_obj_del(tech_ui____initial_actions0);
        tech_ui____initial_actions0 = NULL;
    }
    s_created = false;
    ESP_LOGI(TAG, "Tech weather destroyed");
}

void weather_theme_tech_refresh(void)
{
    if (!s_created) return;

    app_state_t st;
    app_state_get(&st);

    refresh_clock_text(&st);
    refresh_weather_text(&st);
    refresh_air_quality(&st);
    refresh_sensor_cards(&st);
}
