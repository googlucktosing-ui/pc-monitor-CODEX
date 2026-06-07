#include "game_theme.h"
#include "esp_log.h"
#include "app_state.h"
#include <stdio.h>
#include <string.h>
#include "game_theme/ui.h"

static const char *TAG = "GAME_THEME";
static bool s_created = false;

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
    ui_Screen1 = scr;  /* Redirect to active screen */
    
    /* Step 4: Handle initial_actions */
    if (ui____initial_actions0) lv_obj_del(ui____initial_actions0);
    ui____initial_actions0 = lv_obj_create(NULL);
    
    s_created = true;
    ESP_LOGI(TAG, "Game theme created on active screen");
}

void game_theme_destroy(void)
{
    if (!s_created) return;
    
    /* Delete all game theme widgets specifically */
    if (ui_TopBar) lv_obj_del(ui_TopBar);
    if (ui_cpucard) lv_obj_del(ui_cpucard);
    if (ui_gpucard) lv_obj_del(ui_gpucard);
    if (ui_infopanel) lv_obj_del(ui_infopanel);
    if (ui_statusbar) lv_obj_del(ui_statusbar);
    if (ui____initial_actions0) { lv_obj_del(ui____initial_actions0); ui____initial_actions0 = NULL; }
    
    /* Clean screen */
    lv_obj_clean(lv_scr_act());
    
    /* Reset all widget pointers */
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

static inline void safe_label_set_text(lv_obj_t *label, const char *text)
{ if (label) lv_label_set_text(label, text); }
static inline void safe_arc_set_value(lv_obj_t *arc, int16_t val)
{ if (arc) lv_arc_set_value(arc, val); }
static inline void safe_bar_set_value(lv_obj_t *bar, int16_t val, lv_anim_enable_t anim)
{ if (bar) lv_bar_set_value(bar, val, anim); }

void game_theme_refresh(void)
{
    if (!s_created) return;
    app_state_t st;
    app_state_get(&st);
    char buf[32];

    if (st.pc_connected && st.cpu_temp > 0) {
        snprintf(buf, sizeof(buf), "%.0f C", st.cpu_temp);
    } else { snprintf(buf, sizeof(buf), "-- C"); }
    safe_label_set_text(ui_cputempval, buf);

    if (st.pc_connected && st.gpu_temp > 0) {
        snprintf(buf, sizeof(buf), "%.0f C", st.gpu_temp);
    } else { snprintf(buf, sizeof(buf), "-- C"); }
    safe_label_set_text(ui_gputempval, buf);

    if (st.pc_connected) {
        snprintf(buf, sizeof(buf), "%d%%", (int)st.cpu_usage);
        safe_label_set_text(ui_perfval, buf);
        safe_label_set_text(ui_cpupct, buf);
        safe_arc_set_value(ui_cpu_arc, (int)st.cpu_usage);
        float freq = 800.0f + (st.cpu_usage / 100.0f) * 3200.0f;
        snprintf(buf, sizeof(buf), "%.1f GHz", freq / 1000.0f);
        safe_label_set_text(ui_cpufreq, buf);
    } else {
        safe_label_set_text(ui_perfval, "--%%");
        safe_label_set_text(ui_cpupct, "--%%");
        safe_arc_set_value(ui_cpu_arc, 0);
        safe_label_set_text(ui_cpufreq, "-- GHz");
    }

    if (st.pc_connected && st.gpu_usage > 0) {
        snprintf(buf, sizeof(buf), "%d%%", (int)st.gpu_usage);
        safe_label_set_text(ui_gpupct, buf);
        safe_arc_set_value(ui_gpu_arc, (int)st.gpu_usage);
        float gclk = 800.0f + (st.gpu_usage / 100.0f) * 1200.0f;
        snprintf(buf, sizeof(buf), "%.1f GHz", gclk / 1000.0f);
        safe_label_set_text(ui_gpufreq, buf);
    } else {
        safe_label_set_text(ui_gpupct, "--%%");
        safe_arc_set_value(ui_gpu_arc, 0);
        safe_label_set_text(ui_gpufreq, "-- GHz");
    }

    if (st.mem_total > 0) {
        int pct = (int)((st.mem_used / st.mem_total * 100) + 0.5f);
        snprintf(buf, sizeof(buf), "%.1f/%.1f GB", st.mem_used, st.mem_total);
        safe_label_set_text(ui_ramlabel, buf);
        safe_bar_set_value(ui_rambar, pct, LV_ANIM_OFF);
    } else {
        safe_label_set_text(ui_ramlabel, "--/-- GB");
        safe_bar_set_value(ui_rambar, 0, LV_ANIM_OFF);
    }

    if (st.pc_connected) {
        snprintf(buf, sizeof(buf), "DL" " %.1f MB/s", st.net_down);
        safe_label_set_text(ui_netdown, buf);
        snprintf(buf, sizeof(buf), "UL" " %.1f MB/s", st.net_up);
        safe_label_set_text(ui_netup, buf);
    } else {
        safe_label_set_text(ui_netdown, "DL" " -- MB/s");
        safe_label_set_text(ui_netup, "UL" " -- MB/s");
    }

    safe_label_set_text(ui_statusbar, st.pc_connected ? "PC CONNECTED" : "WAITING...");

    if (st.sensor_valid) {
        snprintf(buf, sizeof(buf), "%d.%d C %d%%",
                 st.indoor_temp_x10 / 10, st.indoor_temp_x10 % 10, st.indoor_hum);
        safe_label_set_text(ui_statusmid, buf);
    } else {
        safe_label_set_text(ui_statusmid, "--.-C --%%");
    }
}
