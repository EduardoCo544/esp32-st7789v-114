#pragma once

#include <stdint.h>
#include <stddef.h>

typedef enum {
    SEC_INTRO = 0,
    SEC_VERSO_1,
    SEC_CORO_1,
    SEC_INTERLUDIO,
    SEC_VERSO_2,
    SEC_CORO_2,
    SEC_OUTRO,
} lyric_section_t;

typedef struct {
    uint32_t time_ms;
    uint32_t duration_ms;
    uint8_t  phrase_id;
    lyric_section_t section;
    const char *word; /* NULL en secciones instrumentales */
} lyric_word_t;

#define SONG_TITLE        "Vestido de Besos"
#define SONG_TOTAL_MS     161000U /* 02:41.0 */

static const lyric_word_t SONG_LYRICS[] = {
    /* --- INTRO --- */
    {      0, 18500,  0, SEC_INTRO,      NULL },

    /* --- VERSO 1 --- */
    /* Frase 1: En este manicomio que es la vida */
    {  18500,   300,  1, SEC_VERSO_1,    "En" },
    {  18800,   300,  1, SEC_VERSO_1,    "este" },
    {  19100,   800,  1, SEC_VERSO_1,    "manicomio" },
    {  19900,   300,  1, SEC_VERSO_1,    "que" },
    {  20200,   200,  1, SEC_VERSO_1,    "es" },
    {  20400,   300,  1, SEC_VERSO_1,    "la" },
    {  20700,  1900,  1, SEC_VERSO_1,    "vida" },

    /* Frase 2: De una loca yo me enamoré */
    {  22600,   300,  2, SEC_VERSO_1,    "De" },
    {  22900,   300,  2, SEC_VERSO_1,    "una" },
    {  23200,   600,  2, SEC_VERSO_1,    "loca" },
    {  23800,   400,  2, SEC_VERSO_1,    "yo" },
    {  24200,   300,  2, SEC_VERSO_1,    "me" },
    {  24500,  2300,  2, SEC_VERSO_1,    "enamoré" },

    /* Frase 3: Resulta que se fue anda perdida */
    {  26800,   800,  3, SEC_VERSO_1,    "Resulta" },
    {  27600,   300,  3, SEC_VERSO_1,    "que" },
    {  27900,   300,  3, SEC_VERSO_1,    "se" },
    {  28200,   400,  3, SEC_VERSO_1,    "fue" },
    {  28600,   500,  3, SEC_VERSO_1,    "anda" },
    {  29100,  1900,  3, SEC_VERSO_1,    "perdida" },

    /* Frase 4: Si usted la llega a ver avíseme */
    {  31000,   300,  4, SEC_VERSO_1,    "Si" },
    {  31300,   400,  4, SEC_VERSO_1,    "usted" },
    {  31700,   300,  4, SEC_VERSO_1,    "la" },
    {  32000,   400,  4, SEC_VERSO_1,    "llega" },
    {  32400,   200,  4, SEC_VERSO_1,    "a" },
    {  32600,   600,  4, SEC_VERSO_1,    "ver" },
    {  33200,  2100,  4, SEC_VERSO_1,    "avíseme" },

    /* Frase 5: Suele usar rubor en las mejillas */
    {  35300,   500,  5, SEC_VERSO_1,    "Suele" },
    {  35800,   400,  5, SEC_VERSO_1,    "usar" },
    {  36200,   600,  5, SEC_VERSO_1,    "rubor" },
    {  36800,   300,  5, SEC_VERSO_1,    "en" },
    {  37100,   300,  5, SEC_VERSO_1,    "las" },
    {  37400,  2000,  5, SEC_VERSO_1,    "mejillas" },

    /* Frase 6: En sus labios un rojo carmesí */
    {  39400,   300,  6, SEC_VERSO_1,    "En" },
    {  39700,   300,  6, SEC_VERSO_1,    "sus" },
    {  40000,   600,  6, SEC_VERSO_1,    "labios" },
    {  40600,   300,  6, SEC_VERSO_1,    "un" },
    {  40900,   600,  6, SEC_VERSO_1,    "rojo" },
    {  41500,  1900,  6, SEC_VERSO_1,    "carmesí" },

    /* Frase 7: Y entre sus cosas simples y sencillas */
    {  43400,   200,  7, SEC_VERSO_1,    "Y" },
    {  43600,   400,  7, SEC_VERSO_1,    "entre" },
    {  44000,   300,  7, SEC_VERSO_1,    "sus" },
    {  44300,   600,  7, SEC_VERSO_1,    "cosas" },
    {  44900,   700,  7, SEC_VERSO_1,    "simples" },
    {  45600,   200,  7, SEC_VERSO_1,    "y" },
    {  45800,  1900,  7, SEC_VERSO_1,    "sencillas" },

    /* Frase 8: Lleva algo especial que yo le di */
    {  47700,   500,  8, SEC_VERSO_1,    "Lleva" },
    {  48200,   400,  8, SEC_VERSO_1,    "algo" },
    {  48600,   800,  8, SEC_VERSO_1,    "especial" },
    {  49400,   300,  8, SEC_VERSO_1,    "que" },
    {  49700,   400,  8, SEC_VERSO_1,    "yo" },
    {  50100,   300,  8, SEC_VERSO_1,    "le" },
    {  50400,  1800,  8, SEC_VERSO_1,    "di" },

    /* --- CORO 1 --- */
    {  52200,  2600,  9, SEC_CORO_1,     "Lleva" },

    {  54800,   500, 10, SEC_CORO_1,     "Un" },
    {  55300,  1100, 10, SEC_CORO_1,     "vestido" },
    {  56400,   400, 10, SEC_CORO_1,     "de" },
    {  56800,  2200, 10, SEC_CORO_1,     "besos" },

    {  59000,   400, 11, SEC_CORO_1,     "Que" },
    {  59400,   400, 11, SEC_CORO_1,     "yo" },
    {  59800,   800, 11, SEC_CORO_1,     "mismo" },
    {  60600,  2200, 11, SEC_CORO_1,     "bordé" },

    {  62800,  2600, 12, SEC_CORO_1,     "Lleva" },

    {  65400,   500, 13, SEC_CORO_1,     "Un" },
    {  65900,  1000, 13, SEC_CORO_1,     "vestido" },
    {  66900,   500, 13, SEC_CORO_1,     "de" },
    {  67400,  1400, 13, SEC_CORO_1,     "besos" },

    {  68800,   300, 14, SEC_CORO_1,     "Si" },
    {  69100,   500, 14, SEC_CORO_1,     "acaso" },
    {  69600,   500, 14, SEC_CORO_1,     "lleva" },
    {  70100,   500, 14, SEC_CORO_1,     "más" },
    {  70600,   300, 14, SEC_CORO_1,     "yo" },
    {  70900,   300, 14, SEC_CORO_1,     "no" },
    {  71200,   300, 14, SEC_CORO_1,     "lo" },
    {  71500,  1300, 14, SEC_CORO_1,     "sé" },

    {  72800,   500, 15, SEC_CORO_1,     "No" },
    {  73300,  2200, 15, SEC_CORO_1,     "sé" },

    /* --- INTERLUDIO HABLADO / INSTRUMENTAL --- */
    {  75500, 16800, 16, SEC_INTERLUDIO, NULL },

    /* --- VERSO 2 --- */
    {  92300,   300, 17, SEC_VERSO_2,    "Me" },
    {  92600,   400, 17, SEC_VERSO_2,    "dicen" },
    {  93000,   300, 17, SEC_VERSO_2,    "que" },
    {  93300,   200, 17, SEC_VERSO_2,    "la" },
    {  93500,   600, 17, SEC_VERSO_2,    "busque" },
    {  94100,   400, 17, SEC_VERSO_2,    "río" },
    {  94500,  1900, 17, SEC_VERSO_2,    "arriba" },

    {  96400,   300, 18, SEC_VERSO_2,    "Me" },
    {  96700,   500, 18, SEC_VERSO_2,    "cuentan" },
    {  97200,   200, 18, SEC_VERSO_2,    "que" },
    {  97400,   300, 18, SEC_VERSO_2,    "ya" },
    {  97700,   300, 18, SEC_VERSO_2,    "la" },
    {  98000,   200, 18, SEC_VERSO_2,    "han" },
    {  98200,   700, 18, SEC_VERSO_2,    "podido" },
    {  98900,  1500, 18, SEC_VERSO_2,    "ver" },

    { 100400,   600, 19, SEC_VERSO_2,    "Remar" },
    { 101000,   500, 19, SEC_VERSO_2,    "contra" },
    { 101500,   700, 19, SEC_VERSO_2,    "corriente" },
    { 102200,   300, 19, SEC_VERSO_2,    "en" },
    { 102500,   400, 19, SEC_VERSO_2,    "esta" },
    { 102900,  1600, 19, SEC_VERSO_2,    "vida" },

    { 104500,   300, 20, SEC_VERSO_2,    "Me" },
    { 104800,   600, 20, SEC_VERSO_2,    "advierten" },
    { 105400,   300, 20, SEC_VERSO_2,    "que" },
    { 105700,   200, 20, SEC_VERSO_2,    "es" },
    { 105900,   700, 20, SEC_VERSO_2,    "instinto" },
    { 106600,   300, 20, SEC_VERSO_2,    "de" },
    { 106900,  1900, 20, SEC_VERSO_2,    "mujer" },

    { 108800,   300, 21, SEC_VERSO_2,    "Lo" },
    { 109100,   500, 21, SEC_VERSO_2,    "cierto" },
    { 109600,   200, 21, SEC_VERSO_2,    "es" },
    { 109800,   300, 21, SEC_VERSO_2,    "que" },
    { 110100,   400, 21, SEC_VERSO_2,    "igual" },
    { 110500,   300, 21, SEC_VERSO_2,    "de" },
    { 110800,  2200, 21, SEC_VERSO_2,    "desquiciado" },

    { 113000,   600, 22, SEC_VERSO_2,    "También" },
    { 113600,   400, 22, SEC_VERSO_2,    "anda" },
    { 114000,   500, 22, SEC_VERSO_2,    "otro" },
    { 114500,   500, 22, SEC_VERSO_2,    "loco" },
    { 115000,   400, 22, SEC_VERSO_2,    "por" },
    { 115400,  1700, 22, SEC_VERSO_2,    "ahí" },

    { 117100,   700, 23, SEC_VERSO_2,    "Cantando" },
    { 117800,   400, 23, SEC_VERSO_2,    "una" },
    { 118200,   700, 23, SEC_VERSO_2,    "canción" },
    { 118900,  2400, 23, SEC_VERSO_2,    "desesperado" },

    { 121300,   700, 24, SEC_VERSO_2,    "Cantando" },
    { 122000,   400, 24, SEC_VERSO_2,    "una" },
    { 122400,   700, 24, SEC_VERSO_2,    "canción" },
    { 123100,   300, 24, SEC_VERSO_2,    "que" },
    { 123400,   500, 24, SEC_VERSO_2,    "dice" },
    { 123900,  1900, 24, SEC_VERSO_2,    "así" },

    /* --- CORO 2 --- */
    { 125800,  2700, 25, SEC_CORO_2,     "Lleva" },

    { 128500,   500, 26, SEC_CORO_2,     "Un" },
    { 129000,  1100, 26, SEC_CORO_2,     "vestido" },
    { 130100,   400, 26, SEC_CORO_2,     "de" },
    { 130500,  2100, 26, SEC_CORO_2,     "besos" },

    { 132600,   400, 27, SEC_CORO_2,     "Que" },
    { 133000,   400, 27, SEC_CORO_2,     "yo" },
    { 133400,   800, 27, SEC_CORO_2,     "mismo" },
    { 134200,  2200, 27, SEC_CORO_2,     "bordé" },

    { 136400,  2600, 28, SEC_CORO_2,     "Lleva" },

    { 139000,   500, 29, SEC_CORO_2,     "Un" },
    { 139500,  1000, 29, SEC_CORO_2,     "vestido" },
    { 140500,   500, 29, SEC_CORO_2,     "de" },
    { 141000,  1400, 29, SEC_CORO_2,     "besos" },

    { 142400,   300, 30, SEC_CORO_2,     "Si" },
    { 142700,   500, 30, SEC_CORO_2,     "acaso" },
    { 143200,   500, 30, SEC_CORO_2,     "lleva" },
    { 143700,   500, 30, SEC_CORO_2,     "más" },
    { 144200,   300, 30, SEC_CORO_2,     "yo" },
    { 144500,   300, 30, SEC_CORO_2,     "no" },
    { 144800,   300, 30, SEC_CORO_2,     "lo" },
    { 145100,  1400, 30, SEC_CORO_2,     "sé" },

    /* --- OUTRO --- */
    { 146500,  3000, 31, SEC_OUTRO,      "Lleva" },

    { 149500,   600, 32, SEC_OUTRO,      "Un" },
    { 150100,  1400, 32, SEC_OUTRO,      "vestido" },
    { 151500,   600, 32, SEC_OUTRO,      "de" },
    { 152100,  3700, 32, SEC_OUTRO,      "besos" },

    { 155800,   700, 33, SEC_OUTRO,      "Un" },
    { 156500,  1500, 33, SEC_OUTRO,      "vestido" },
    { 158000,   700, 33, SEC_OUTRO,      "de" },
    { 158700,  2300, 33, SEC_OUTRO,      "besos" },
};

#define SONG_LYRICS_COUNT (sizeof(SONG_LYRICS) / sizeof(SONG_LYRICS[0]))
