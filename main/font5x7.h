#pragma once

#include <stdint.h>
#include <stddef.h>

#define FONT_GLYPH_W     5
#define FONT_GLYPH_H     10
#define FONT_ADVANCE_X   6

/*
 * Decodifica el siguiente punto de codigo UTF-8 de *str y avanza el puntero.
 * Retorna 0 al llegar al terminador nulo.
 */
uint32_t font_utf8_next(const char **str);

/*
 * Llena out_rows[FONT_GLYPH_H] con el bitmap (bits 4..0 de izquierda a derecha)
 * del caracter Unicode solicitado (ASCII + acentos en espanol + nota musical).
 */
void font_get_glyph(uint32_t codepoint, uint8_t out_rows[FONT_GLYPH_H]);

/* Calcula el ancho en pixeles de una cadena UTF-8 a escala dada (1, 2, 3...) */
int font_measure_utf8(const char *text, int scale);
