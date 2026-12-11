#include <stdint.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_idf_version.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"

#include "display_config.h"

static const char *TAG = "st7789v_114";

/* Convierte RGB888 a RGB565 en orden big-endian para transmision SPI al ST7789V */
static inline uint16_t rgb565_be(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t color = ((uint16_t)(r & 0xF8) << 8) |
                     ((uint16_t)(g & 0xFC) << 3) |
                     ((uint16_t)(b >> 3));
    return (uint16_t)((color >> 8) | (color << 8));
}

static esp_err_t fill_screen(esp_lcd_panel_handle_t panel, uint16_t *line_buf, uint16_t color_be)
{
    const size_t pixels_per_chunk = LCD_H_RES * LCD_DRAW_LINES;
    for (size_t i = 0; i < pixels_per_chunk; i++) {
        line_buf[i] = color_be;
    }

    for (int y = 0; y < LCD_V_RES; y += LCD_DRAW_LINES) {
        int y_end = y + LCD_DRAW_LINES;
        if (y_end > LCD_V_RES) {
            y_end = LCD_V_RES;
        }
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, y, LCD_H_RES, y_end, line_buf);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

static esp_err_t draw_color_bars(esp_lcd_panel_handle_t panel, uint16_t *line_buf)
{
    const uint16_t bars[] = {
        rgb565_be(255, 0, 0),     // Rojo
        rgb565_be(0, 255, 0),     // Verde
        rgb565_be(0, 0, 255),     // Azul
        rgb565_be(255, 255, 0),   // Amarillo
        rgb565_be(0, 255, 255),   // Cian
        rgb565_be(255, 0, 255),   // Magenta
        rgb565_be(255, 255, 255), // Blanco
        rgb565_be(0, 0, 0),       // Negro
    };
    const int num_bars = (int)(sizeof(bars) / sizeof(bars[0]));
    const int bar_height = LCD_V_RES / num_bars;

    for (int b = 0; b < num_bars; b++) {
        int y_start = b * bar_height;
        int y_end = (b == num_bars - 1) ? LCD_V_RES : (y_start + bar_height);
        for (int y = y_start; y < y_end; y += LCD_DRAW_LINES) {
            int chunk_end = y + LCD_DRAW_LINES;
            if (chunk_end > y_end) {
                chunk_end = y_end;
            }
            size_t count = (size_t)LCD_H_RES * (size_t)(chunk_end - y);
            for (size_t i = 0; i < count; i++) {
                line_buf[i] = bars[b];
            }
            esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, y, LCD_H_RES, chunk_end, line_buf);
            if (err != ESP_OK) {
                return err;
            }
        }
    }
    return ESP_OK;
}

void app_main(void)
{
    ESP_LOGI(TAG, "Inicializando pantalla TFT IPS 1.14\" ST7789V (%dx%d)", LCD_H_RES, LCD_V_RES);

    /* 1. Configurar backlight (apagado durante la inicializacion) */
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << LCD_PIN_BLK,
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
    ESP_ERROR_CHECK(gpio_set_level(LCD_PIN_BLK, !LCD_BLK_ON_LEVEL));

    /* 2. Inicializar bus SPI (4 hilos) */
    spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_PIN_SCLK,
        .mosi_io_num = LCD_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * LCD_DRAW_LINES * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    /* 3. Configurar interfaz SPI del panel LCD */
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_PIN_DC,
        .cs_gpio_num = LCD_PIN_CS,
        .pclk_hz = LCD_SPI_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_config, &io_handle));

    /* 4. Inicializar controlador ST7789V */
    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_PIN_RST,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
#else
        .rgb_endian = LCD_RGB_ENDIAN_RGB,
#endif
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));

    /* Los paneles IPS ST7789V normalmente requieren inversion de color activada */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
    /* Offset para cristal 135x240 dentro de la GRAM 240x320 del ST7789V */
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel_handle, LCD_OFFSET_X, LCD_OFFSET_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    /* 5. Reservar buffer DMA para dibujar */
    uint16_t *line_buf = heap_caps_malloc(LCD_H_RES * LCD_DRAW_LINES * sizeof(uint16_t), MALLOC_CAP_DMA);
    assert(line_buf != NULL);

    /* Encender backlight */
    ESP_ERROR_CHECK(gpio_set_level(LCD_PIN_BLK, LCD_BLK_ON_LEVEL));
    ESP_LOGI(TAG, "Pantalla lista. Iniciando ciclo de prueba de colores...");

    const uint16_t test_colors[] = {
        rgb565_be(255, 0, 0),     // Rojo
        rgb565_be(0, 255, 0),     // Verde
        rgb565_be(0, 0, 255),     // Azul
        rgb565_be(255, 255, 255), // Blanco
    };

    while (1) {
        ESP_ERROR_CHECK(draw_color_bars(panel_handle, line_buf));
        vTaskDelay(pdMS_TO_TICKS(3000));

        for (size_t i = 0; i < sizeof(test_colors) / sizeof(test_colors[0]); i++) {
            ESP_ERROR_CHECK(fill_screen(panel_handle, line_buf, test_colors[i]));
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}
