#pragma once

#include "driver/spi_master.h"

/*
 * Especificaciones de pantalla TFT LCD IPS 1.14"
 * - Panel (flex FPC 13 pines): NFP114H-01AF
 * - Controlador (Driver IC):   ST7789V
 * - Resolucion:                135 x 240 px (orientacion vertical)
 * - Interfaz:                  4-SPI via cabezal J1 de 8 pines
 * - PCB:                       Ver:1.1 (3.3 V alimentacion y logica)
 */

/*
 * Orientacion horizontal (240x135, 90 grados horario):
 * - swap_xy = true, mirror_x = true, mirror_y = false (MADCTL = 0x60)
 * - Offset dentro de la GRAM 320x240 del ST7789V: X = 40, Y = 53
 */
#define LCD_H_RES               240
#define LCD_V_RES               135
#define LCD_OFFSET_X            40
#define LCD_OFFSET_Y            53
#define LCD_SWAP_XY             true
#define LCD_MIRROR_X            true
#define LCD_MIRROR_Y            false

/* Configuracion SPI (VSPI en ESP32 clasico) */
#define LCD_SPI_HOST            SPI3_HOST
#define LCD_SPI_CLOCK_HZ        (26 * 1000 * 1000)  // 26 MHz (~45 FPS a pantalla completa; baja a 20 MHz si hay ruido)

/* Boton BOOT integrado en el ESP32 (reinicia la cancion a 00:00 para sincronizar) */
#define BTN_SYNC_GPIO           0

/* Pines sugeridos para ESP32 clasico (WROOM / DevKit v1) */
#define LCD_PIN_SCLK            18  // J1: SCL / SCK
#define LCD_PIN_MOSI            23  // J1: SDA / MOSI
#define LCD_PIN_CS              5   // J1: CS
#define LCD_PIN_DC              21  // J1: DC (Data/Command)
#define LCD_PIN_RST             22  // J1: RES / RST
#define LCD_PIN_BLK             4   // J1: BLK / BL (Backlight, activo en alto)

#define LCD_BLK_ON_LEVEL        1
#define LCD_DRAW_LINES          20
