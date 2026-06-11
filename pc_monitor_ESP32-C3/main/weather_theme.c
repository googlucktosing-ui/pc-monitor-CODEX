#include "weather_theme.h"
#include "esp_log.h"
#include "app_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "weather_theme/ui.h"

static const char *TAG = "AuroraWeather";
static bool s_created = false;

static lv_obj_t *s_cloud_l = NULL;
static lv_obj_t *s_cloud_m = NULL;
static lv_obj_t *s_cloud_base = NULL;
static lv_obj_t *s_rain_1 = NULL;
static lv_obj_t *s_rain_2 = NULL;
static lv_obj_t *s_rain_3 = NULL;
static lv_obj_t *s_snow_1 = NULL;
static lv_obj_t *s_snow_2 = NULL;
static lv_obj_t *s_snow_3 = NULL;
static lv_obj_t *s_fog_1 = NULL;
static lv_obj_t *s_fog_2 = NULL;
static lv_obj_t *s_lightning = NULL;

extern lv_obj_t *ui_panel_air_quality __attribute__((weak));
extern lv_obj_t *ui_label_air_quality __attribute__((weak));
extern lv_obj_t *ui_label_pm25_value __attribute__((weak));
extern lv_obj_t *ui_labelindoortempvalue __attribute__((weak));
extern lv_obj_t *ui_labelindoorhumivalue __attribute__((weak));
extern lv_obj_t *ui_labeloutdoortempvalue __attribute__((weak));
extern lv_obj_t *ui_labeloutdoorhumivalue __attribute__((weak));
extern lv_obj_t *ui_bar_indoor_temp_value __attribute__((weak));
extern lv_obj_t *ui_bar_indoor_humi_value __attribute__((weak));
extern lv_obj_t *ui_bar_outdoor_temp_value __attribute__((weak));
extern lv_obj_t *ui_bar_outdoor_humi_value __attribute__((weak));

static inline void safe_label_set_text(lv_obj_t *l, const char *t)
{ if (l && t) lv_label_set_text(l, t); }

static inline lv_obj_t *weak_lv_obj(lv_obj_t **ref)
{ return ref ? *ref : NULL; }

typedef enum {
    WEATHER_ICON_SUNNY,
    WEATHER_ICON_PARTLY_CLOUDY,
    WEATHER_ICON_CLOUDY,
    WEATHER_ICON_RAIN,
    WEATHER_ICON_SNOW,
    WEATHER_ICON_FOG,
    WEATHER_ICON_THUNDER
} weather_icon_kind_t;

static lv_obj_t *create_icon_part(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_width(obj, w);
    lv_obj_set_height(obj, h);
    lv_obj_set_x(obj, x);
    lv_obj_set_y(obj, y);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_radius(obj, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    return obj;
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
    lv_obj_t *sun[] = { ui_sun_core, ui_sun_ray_top, ui_sun_ray_bottom, ui_sun_ray_left, ui_sun_ray_right };
    set_group_visible(sun, sizeof(sun) / sizeof(sun[0]), visible);
}

static void weather_icon_overlay_create(void)
{
    if (s_cloud_l || !ui_WeatherScreen) return;

    s_cloud_l = create_icon_part(ui_WeatherScreen, 188, 68, 18, 14, 7, 0x68C7F3);
    s_cloud_m = create_icon_part(ui_WeatherScreen, 201, 62, 24, 22, 11, 0x6FD0FF);
    s_cloud_base = create_icon_part(ui_WeatherScreen, 185, 78, 42, 13, 6, 0x62C4F2);

    s_rain_1 = create_icon_part(ui_WeatherScreen, 192, 93, 3, 10, 2, 0x4DBDFF);
    s_rain_2 = create_icon_part(ui_WeatherScreen, 204, 94, 3, 10, 2, 0x4DBDFF);
    s_rain_3 = create_icon_part(ui_WeatherScreen, 216, 93, 3, 10, 2, 0x4DBDFF);

    s_snow_1 = create_icon_part(ui_WeatherScreen, 193, 94, 5, 5, 3, 0xEAF8FF);
    s_snow_2 = create_icon_part(ui_WeatherScreen, 205, 97, 5, 5, 3, 0xEAF8FF);
    s_snow_3 = create_icon_part(ui_WeatherScreen, 217, 94, 5, 5, 3, 0xEAF8FF);

    s_fog_1 = create_icon_part(ui_WeatherScreen, 186, 70, 40, 3, 2, 0xA6B9C0);
    s_fog_2 = create_icon_part(ui_WeatherScreen, 192, 81, 34, 3, 2, 0xA6B9C0);
    s_lightning = create_icon_part(ui_WeatherScreen, 206, 90, 7, 14, 2, 0xFFCF2E);
}

static void weather_icon_overlay_destroy(void)
{
    lv_obj_t *objs[] = {
        s_cloud_l, s_cloud_m, s_cloud_base,
        s_rain_1, s_rain_2, s_rain_3,
        s_snow_1, s_snow_2, s_snow_3,
        s_fog_1, s_fog_2, s_lightning
    };
    for (size_t i = 0; i < sizeof(objs) / sizeof(objs[0]); ++i) {
        if (objs[i]) lv_obj_del(objs[i]);
    }
    s_cloud_l = NULL; s_cloud_m = NULL; s_cloud_base = NULL;
    s_rain_1 = NULL; s_rain_2 = NULL; s_rain_3 = NULL;
    s_snow_1 = NULL; s_snow_2 = NULL; s_snow_3 = NULL;
    s_fog_1 = NULL; s_fog_2 = NULL; s_lightning = NULL;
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
    lv_obj_t *clouds[] = { s_cloud_l, s_cloud_m, s_cloud_base };
    lv_obj_t *rain[] = { s_rain_1, s_rain_2, s_rain_3 };
    lv_obj_t *snow[] = { s_snow_1, s_snow_2, s_snow_3 };
    lv_obj_t *fog[] = { s_fog_1, s_fog_2 };

    set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), false);
    set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), false);
    set_group_visible(snow, sizeof(snow) / sizeof(snow[0]), false);
    set_group_visible(fog, sizeof(fog) / sizeof(fog[0]), false);
    set_obj_visible(s_lightning, false);

    switch (kind) {
    case WEATHER_ICON_SUNNY:
        set_sun_visible(true);
        break;
    case WEATHER_ICON_PARTLY_CLOUDY:
        set_sun_visible(true);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        break;
    case WEATHER_ICON_CLOUDY:
        set_sun_visible(false);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        break;
    case WEATHER_ICON_RAIN:
        set_sun_visible(false);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), true);
        break;
    case WEATHER_ICON_SNOW:
        set_sun_visible(false);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(snow, sizeof(snow) / sizeof(snow[0]), true);
        break;
    case WEATHER_ICON_FOG:
        set_sun_visible(false);
        set_group_visible(fog, sizeof(fog) / sizeof(fog[0]), true);
        break;
    case WEATHER_ICON_THUNDER:
        set_sun_visible(false);
        set_group_visible(clouds, sizeof(clouds) / sizeof(clouds[0]), true);
        set_group_visible(rain, sizeof(rain) / sizeof(rain[0]), true);
        set_obj_visible(s_lightning, true);
        break;
    }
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

static void weather_theme_refresh_air_quality(const app_state_t *st)
{
    if (!st || !st->air_quality_valid) return;

    char buf[16];
    uint32_t color = air_quality_color(st->air_quality_text);
    snprintf(buf, sizeof(buf), "%d", st->pm25);

    safe_label_set_text(ui_lbl_aqi_t, "PM2.5");
    safe_label_set_text(ui_lbl_aqi_v, buf);

    if (&ui_label_pm25_value && ui_label_pm25_value) {
        safe_label_set_text(ui_label_pm25_value, buf);
    }
    if (&ui_label_air_quality && ui_label_air_quality) {
        lv_obj_set_width(ui_label_air_quality, 34);
        lv_obj_set_x(ui_label_air_quality, 84);
        lv_obj_set_style_text_font(ui_label_air_quality, &ui_font_weathercn14, LV_PART_MAIN | LV_STATE_DEFAULT);
        safe_label_set_text(ui_label_air_quality, st->air_quality_text);
    }
    if (&ui_panel_air_quality && ui_panel_air_quality) {
        lv_obj_set_style_bg_color(ui_panel_air_quality, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(ui_panel_air_quality, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static int clamp_int(int value, int min, int max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

static void set_bar_width(lv_obj_t *bar, int width)
{
    if (bar) lv_obj_set_width(bar, clamp_int(width, 0, 92));
}

static void weather_theme_refresh_sensor_cards(const app_state_t *st)
{
    char buf[24];

    if (st && st->sensor_valid) {
        snprintf(buf, sizeof(buf), "%d.%d℃", st->indoor_temp_x10 / 10, abs(st->indoor_temp_x10 % 10));
        safe_label_set_text(weak_lv_obj(&ui_labelindoortempvalue), buf);
        set_bar_width(weak_lv_obj(&ui_bar_indoor_temp_value), (clamp_int(st->indoor_temp_x10, 0, 500) * 92) / 500);

        snprintf(buf, sizeof(buf), "%d%%", st->indoor_hum);
        safe_label_set_text(weak_lv_obj(&ui_labelindoorhumivalue), buf);
        set_bar_width(weak_lv_obj(&ui_bar_indoor_humi_value), (clamp_int(st->indoor_hum, 0, 100) * 92) / 100);
    }

    if (st && st->weather_valid) {
        snprintf(buf, sizeof(buf), "%d℃", st->outdoor_temp);
        safe_label_set_text(weak_lv_obj(&ui_labeloutdoortempvalue), buf);
        set_bar_width(weak_lv_obj(&ui_bar_outdoor_temp_value), (clamp_int(st->outdoor_temp, 0, 50) * 92) / 50);

        if (st->outdoor_hum >= 0) {
            snprintf(buf, sizeof(buf), "%d%%", st->outdoor_hum);
            safe_label_set_text(weak_lv_obj(&ui_labeloutdoorhumivalue), buf);
            set_bar_width(weak_lv_obj(&ui_bar_outdoor_humi_value), (clamp_int(st->outdoor_hum, 0, 100) * 92) / 100);
            safe_label_set_text(ui_lbl_hum_v, buf);
        }
    }
}

void weather_theme_create(lv_obj_t *parent)
{
    if (s_created) return;

    lv_obj_t *scr = parent ? parent : lv_scr_act();
    if (!scr) { ESP_LOGE(TAG, "No target parent"); return; }

    /* Set ui_WeatherScreen to parent, init will skip screen creation */
    ui_WeatherScreen = scr;
    
    /* Initialize widgets directly on parent (no temp screen, no reparent) */
    ui_WeatherScreen_screen_init();
    weather_icon_overlay_create();

    /* Handle initial_actions */
    if (!ui____initial_actions0) {
        ui____initial_actions0 = lv_obj_create(NULL);
    }

        s_created = true;
    ESP_LOGI(TAG, "Aurora Weather created");
}

void weather_theme_destroy(void)
{
    if (!s_created) return;

    /* Only delete Aurora Weather objects from the active screen, not everything */
    if (ui_lbl_city) lv_obj_del(ui_lbl_city);
    if (ui_lbl_date) lv_obj_del(ui_lbl_date);
    if (ui_lbl_condition) lv_obj_del(ui_lbl_condition);
    if (ui_lbl_clock) lv_obj_del(ui_lbl_clock);
    if (ui_lbl_sec) lv_obj_del(ui_lbl_sec);
    if (ui_lbl_ampm) lv_obj_del(ui_lbl_ampm);
    if (ui_lbl_temp) lv_obj_del(ui_lbl_temp);
    if (ui_lbl_temp_unit) lv_obj_del(ui_lbl_temp_unit);
    if (ui_lbl_feels) lv_obj_del(ui_lbl_feels);
    if (ui_lbl_city) lv_obj_del(ui_lbl_city);
    if (ui_frame) lv_obj_del(ui_frame);
    if (ui_top_accent) lv_obj_del(ui_top_accent);
    if (ui_badge_cond) lv_obj_del(ui_badge_cond);
    if (ui_sun_core) lv_obj_del(ui_sun_core);
    if (ui_sun_ray_top) lv_obj_del(ui_sun_ray_top);
    if (ui_sun_ray_bottom) lv_obj_del(ui_sun_ray_bottom);
    if (ui_sun_ray_left) lv_obj_del(ui_sun_ray_left);
    if (ui_sun_ray_right) lv_obj_del(ui_sun_ray_right);
    if (ui_aqi_card) lv_obj_del(ui_aqi_card);
    if (ui_lbl_aqi_t) lv_obj_del(ui_lbl_aqi_t);
    if (ui_lbl_aqi_v) lv_obj_del(ui_lbl_aqi_v);
    if (ui_uv_card) lv_obj_del(ui_uv_card);
    if (ui_lbl_uv_t) lv_obj_del(ui_lbl_uv_t);
    if (ui_lbl_uv_v) lv_obj_del(ui_lbl_uv_v);
    if (ui_grid_left) lv_obj_del(ui_grid_left);
    if (ui_lbl_hum_t) lv_obj_del(ui_lbl_hum_t);
    if (ui_lbl_hum_v) lv_obj_del(ui_lbl_hum_v);
    if (ui_hum_bar_bg) lv_obj_del(ui_hum_bar_bg);
    if (ui_hum_bar_fill) lv_obj_del(ui_hum_bar_fill);
    if (ui_lbl_wind_t) lv_obj_del(ui_lbl_wind_t);
    if (ui_lbl_wind_v) lv_obj_del(ui_lbl_wind_v);
    if (ui_grid_right) lv_obj_del(ui_grid_right);
    if (ui_lbl_press_t) lv_obj_del(ui_lbl_press_t);
    if (ui_lbl_press_v) lv_obj_del(ui_lbl_press_v);
    if (ui_press_bar_bg) lv_obj_del(ui_press_bar_bg);
    if (ui_press_bar_fill) lv_obj_del(ui_press_bar_fill);
    if (ui_lbl_rain_t) lv_obj_del(ui_lbl_rain_t);
    if (ui_lbl_rain_v) lv_obj_del(ui_lbl_rain_v);
    if (ui_low_strip) lv_obj_del(ui_low_strip);
    if (ui_low_strip_fill) lv_obj_del(ui_low_strip_fill);
    weather_icon_overlay_destroy();

    if (ui____initial_actions0) { lv_obj_del(ui____initial_actions0); ui____initial_actions0 = NULL; }

    /* Reset pointers */
    ui_WeatherScreen = NULL; ui_frame = NULL;
    ui_top_accent = NULL; ui_lbl_city = NULL; ui_lbl_date = NULL;
    ui_badge_cond = NULL; ui_lbl_condition = NULL;
    ui_lbl_clock = NULL; ui_lbl_sec = NULL; ui_lbl_ampm = NULL;
    ui_sun_core = NULL; ui_sun_ray_top = NULL; ui_sun_ray_bottom = NULL;
    ui_sun_ray_left = NULL; ui_sun_ray_right = NULL;
    ui_lbl_temp = NULL; ui_lbl_temp_unit = NULL; ui_lbl_feels = NULL;
    ui_aqi_card = NULL; ui_lbl_aqi_t = NULL; ui_lbl_aqi_v = NULL;
    ui_uv_card = NULL; ui_lbl_uv_t = NULL; ui_lbl_uv_v = NULL;
    ui_grid_left = NULL; ui_lbl_hum_t = NULL; ui_lbl_hum_v = NULL;
    ui_hum_bar_bg = NULL; ui_hum_bar_fill = NULL;
    ui_lbl_wind_t = NULL; ui_lbl_wind_v = NULL;
    ui_grid_right = NULL; ui_lbl_press_t = NULL; ui_lbl_press_v = NULL;
    ui_press_bar_bg = NULL; ui_press_bar_fill = NULL;
    ui_lbl_rain_t = NULL; ui_lbl_rain_v = NULL;
    ui_low_strip = NULL; ui_low_strip_fill = NULL;

    s_created = false;
    ESP_LOGI(TAG, "Aurora Weather destroyed");
}

void weather_theme_refresh(void)
{
    if (!s_created) return;

    app_state_t st;
    app_state_get(&st);
    char buf[64];

    if (st.weather_valid) {
        safe_label_set_text(ui_lbl_city, st.city);
        safe_label_set_text(ui_lbl_condition, st.weather_text);
        weather_icon_apply(weather_icon_from_state(&st));
        snprintf(buf, sizeof(buf), "%d", st.outdoor_temp);
        safe_label_set_text(ui_lbl_temp, buf);
        snprintf(buf, sizeof(buf), "体感 %d℃", st.outdoor_temp + 2);
        safe_label_set_text(ui_lbl_feels, buf);
    }

    weather_theme_refresh_air_quality(&st);
    weather_theme_refresh_sensor_cards(&st);

    if (st.time_valid) {
        snprintf(buf, sizeof(buf), "%s %s", st.date, st.weekday);
        safe_label_set_text(ui_lbl_date, buf);
        safe_label_set_text(ui_lbl_clock, st.time_text);
    }

    safe_label_set_text(ui_lbl_sec, "00");
}
