idf_component_register(
    SRCS "main.c" "font5x7.c" "gfx.c"
    INCLUDE_DIRS "."
    REQUIRES esp_lcd driver esp_timer
)
