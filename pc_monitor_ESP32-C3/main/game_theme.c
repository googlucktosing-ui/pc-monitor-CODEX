#include "game_theme.h"
#include "esp_log.h"
#include "app_state.h"
#include <stdio.h>
#include <string.h>
#include "game_theme/ui.h"

static const char *TAG = "GAME_THEME";
static bool s_created = false;

/* Static buffers to avoid heap allocation/free during refresh.
   Each label gets its own buffer so no use-after-free. */
static char buf_cpu_temp[32];
static char buf_gpu_temp[32];
static char buf_perf[32];
static char buf_cpu_pct[32];
static char buf_cpu_freq[32];
static char buf_gpu_pct[32];
static char buf_gpu_freq[32];
static char buf_ram[32];
static char buf_net_down[48];
static char buf_net_up[48];
/* static char buf_status[32]; -- reserved for future use */
static char buf_sensor[48];

extern void ui_Screen1_screen_init(void);
extern void ui_Screen1_screen_destroy(void);

void game_theme_create(void)
{
    if (s_created) return;
    
    lv_obj_t *scr = lv_scr_act();
    if (!scr) { ESP_LOGE(TAG, "No active screen"); return; }
    
    /* Step 1: Create widgets on temporary screen */
    ui_Screen1_screen_init();
    
    /* Step 2: Reparent all top-level containers to active screen */
    lv_obj_t *widgets[] = { ui_TopBar, ui_cpucard, ui_gpucard, ui_infopanel, ui_statusbar };
    for (int i = 0; i < 5; i++) {
        if (widgets[i]) lv_obj_set_parent(widgets[i], scr);
    }
    
    /* Step 3: Delete the empty temporary screen */
    if (ui_Screen1) lv_obj_del(ui_Screen1);
    ui_Screen1 = scr;
    
    /* Step 4: Handle initial_actions */
    if (ui____initial_actions0) lv_obj_del(ui____initial_actions0);
    ui____initial_actions0 = lv_obj_create(NULL);
    
    s_created = true;
    ESP_LOGI(TAG, "Game theme created on active screen");
}

void game_theme_destroy(void)
{
    if (!s_created) return;
    
    if (ui_TopBar) lv_obj_del(ui_TopBar);
    if (ui_cpucard) lv_obj_del(ui_cpucard);
    if (ui_gpucard) lv_obj_del(ui_gpucard);
    if (ui_infopanel) lv_obj_del(ui_infopanel);
    if (ui_statusbar) lv_obj_del(ui_statusbar);
    if (ui____initial_actions0) { lv_obj_del(ui____initial_actions0); ui____initial_actions0 = NULL; }
    
    lv_obj_clean(lv_scr_act());
    
    ui_Screen1 = NULL; ui_TopBar = NULL;
    ui_cputemptitle = NULL; ui_cputempval = NULL;
    ui_gputemptitle = NULL; ui_gputempval = NULL;
    ui_perftitle = NULL; ui_perfval = NULL;
    ui_cpucard = NULL; ui_cpu_arc = NULL; ui_cpupct = NULL;
    ui_cpulabel = NULL; ui_cpufreq = NULL;
    ui_gpucard = NULL; ui_gpu_arc = NULL; ui_gpupct = NULL;
    ui_gpulabel = NULL; ui_gpufreq = NULL;
    ui_infopanel = NULL; ui_ramlabel = NULL;
    ui_netdown = NULL; ui_netup = NULL; ui_rambar = NULL;
    ui_statusbar = NULL; ui_statusmid = NULL;
    
    s_created = false;
    ESP_LOGI(TAG, "Game theme destroyed");
}

/* Use text_static to avoid lv_mem_free calls that corrupt TLSF heap */
static inline void safe_label_set_text_static(lv_obj_t *label, const char *text)
{ if (label) lv_label_set_text_static(label, text); }
static inline void safe_arc_set_value(lv_obj_t *arc, int16_t val)
{ if (arc) lv_arc_set_value(arc, val); }
static inline void safe_bar_set_value(lv_obj_t *bar, int16_t val, lv_anim_enable_t anim)
{ if (bar) lv_bar_set_value(bar, val, anim); }

void game_theme_refresh(void)
{
    if (!s_created) return;
    app_state_t st;
    app_state_get(&st);

    /* CPU Temperature */
    if (st.pc_connected && st.cpu_temp > 0)
        snprintf(buf_cpu_temp, sizeof(buf_cpu_temp), "%.0f\302\260C", st.cpu_temp);
    else
        snprintf(buf_cpu_temp, sizeof(buf_cpu_temp), "--\302\260C");
    safe_label_set_text_static(ui_cputempval, buf_cpu_temp);

    /* GPU Temperature */
    if (st.pc_connected && st.gpu_temp > 0)
        snprintf(buf_gpu_temp, sizeof(buf_gpu_temp), "%.0f\302\260C", st.gpu_temp);
    else
        snprintf(buf_gpu_temp, sizeof(buf_gpu_temp), "--\302\260C");
    safe_label_set_text_static(ui_gputempval, buf_gpu_temp);

    /* CPU Usage */
    if (st.pc_connected) {
        snprintf(buf_perf, sizeof(buf_perf), "%d%%", (int)st.cpu_usage);
        snprintf(buf_cpu_pct, sizeof(buf_cpu_pct), "%d%%", (int)st.cpu_usage);
        safe_arc_set_value(ui_cpu_arc, (int)st.cpu_usage);
        float freq = 800.0f + (st.cpu_usage / 100.0f) * 3200.0f;
        snprintf(buf_cpu_freq, sizeof(buf_cpu_freq), "%.1f GHz", freq / 1000.0f);
    } else {
        snprintf(buf_perf, sizeof(buf_perf), "--%%");
        snprintf(buf_cpu_pct, sizeof(buf_cpu_pct), "--%%");
        safe_arc_set_value(ui_cpu_arc, 0);
        snprintf(buf_cpu_freq, sizeof(buf_cpu_freq), "-- GHz");
    }
    safe_label_set_text_static(ui_perfval, buf_perf);
    safe_label_set_text_static(ui_cpupct, buf_cpu_pct);
    safe_label_set_text_static(ui_cpufreq, buf_cpu_freq);

    /* GPU Usage */
    if (st.pc_connected && st.gpu_usage > 0) {
        snprintf(buf_gpu_pct, sizeof(buf_gpu_pct), "%d%%", (int)st.gpu_usage);
        safe_arc_set_value(ui_gpu_arc, (int)st.gpu_usage);
        float gclk = 800.0f + (st.gpu_usage / 100.0f) * 1200.0f;
        snprintf(buf_gpu_freq, sizeof(buf_gpu_freq), "%.1f GHz", gclk / 1000.0f);
    } else {
        snprintf(buf_gpu_pct, sizeof(buf_gpu_pct), "--%%");
        safe_arc_set_value(ui_gpu_arc, 0);
        snprintf(buf_gpu_freq, sizeof(buf_gpu_freq), "-- GHz");
    }
    safe_label_set_text_static(ui_gpupct, buf_gpu_pct);
    safe_label_set_text_static(ui_gpufreq, buf_gpu_freq);

    /* RAM */
    if (st.mem_total > 0) {
        int pct = (int)((st.mem_used / st.mem_total * 100) + 0.5f);
        snprintf(buf_ram, sizeof(buf_ram), "%.1f/%.1f GB", st.mem_used, st.mem_total);
        safe_bar_set_value(ui_rambar, pct, LV_ANIM_OFF);
    } else {
        snprintf(buf_ram, sizeof(buf_ram), "--/-- GB");
        safe_bar_set_value(ui_rambar, 0, LV_ANIM_OFF);
    }
    safe_label_set_text_static(ui_ramlabel, buf_ram);

    /* Network */
    if (st.pc_connected) {
        snprintf(buf_net_down, sizeof(buf_net_down), "DL" " %.1f MB/s", st.net_down);
        snprintf(buf_net_up, sizeof(buf_net_up), "UL" " %.1f MB/s", st.net_up);
    } else {
        snprintf(buf_net_down, sizeof(buf_net_down), "DL" " -- MB/s");
        snprintf(buf_net_up, sizeof(buf_net_up), "UL" " -- MB/s");
    }
    safe_label_set_text_static(ui_netdown, buf_net_down);
    safe_label_set_text_static(ui_netup, buf_net_up);

    /* Indoor DHT11 sensor */
    if (st.sensor_valid)
        snprintf(buf_sensor, sizeof(buf_sensor), "INDOOR  T %d.%dC   H %d%%",
                 st.indoor_temp_x10 / 10, st.indoor_temp_x10 % 10, st.indoor_hum);
    else
        snprintf(buf_sensor, sizeof(buf_sensor), "INDOOR  T --.-C   H --%%");
    safe_label_set_text_static(ui_statusmid, buf_sensor);
}

