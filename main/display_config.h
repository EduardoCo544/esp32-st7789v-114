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

#define LCD_H_RES               135
#define LCD_V_RES               240

/*
 * Offset dentro de la GRAM interna de 240x320 del ST7789V:
 * - Vertical (135x240):   X = 52, Y = 40
 * - Horizontal (240x135): X = 40, Y = 53 (al activar swap_xy)
 */
#define LCD_OFFSET_X            52
#define LCD_OFFSET_Y            40

/* Configuracion SPI (VSPI en ESP32 clasico) */
#define LCD_SPI_HOST            SPI3_HOST
#define LCD_SPI_CLOCK_HZ        (20 * 1000 * 1000)  // 20 MHz (seguro en protoboard; hasta 40 MHz en cables cortos)

/* Pines sugeridos para ESP32 clasico (WROOM / DevKit v1) */
#define LCD_PIN_SCLK            18  // J1: SCL / SCK
#define LCD_PIN_MOSI            23  // J1: SDA / MOSI
#define LCD_PIN_CS              5   // J1: CS
#define LCD_PIN_DC              21  // J1: DC (Data/Command)
#define LCD_PIN_RST             22  // J1: RES / RST
#define LCD_PIN_BLK             4   // J1: BLK / BL (Backlight, activo en alto)

#define LCD_BLK_ON_LEVEL        1
#define LCD_DRAW_LINES          20
