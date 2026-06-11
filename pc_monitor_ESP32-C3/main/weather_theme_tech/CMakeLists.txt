SET(SOURCES screens/ui_Screen1.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    fonts/ui_font_weathercn10.c
    fonts/ui_font_weathercn12.c
    fonts/ui_font_weathercn14.c
    fonts/ui_font_weathercn20.c
    fonts/ui_font_digital72.c
    fonts/ui_font_digital38.c
    fonts/ui_font_digital22.c
    fonts/ui_font_digital18.c
    fonts/ui_font_weathercn16.c
    fonts/ui_font_weathercn18.c
    fonts/ui_font_weathercn26.c
    fonts/ui_font_digital16.c
    fonts/ui_font_digital14.c)

add_library(ui ${SOURCES})
