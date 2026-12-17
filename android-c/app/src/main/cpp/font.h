#ifndef CRONOTOOLS_FONT_H
#define CRONOTOOLS_FONT_H

#include "gfx.h"

/* Testo con il font di sistema di Android, rasterizzato via android.graphics
 * in un atlante di glifi. Dimensioni in dp, tracking in em (come il CSS). */

typedef struct {
    float size;
    int weight;
    float tracking;
} Font;

static inline Font font_make(float size, int weight, float tracking) {
    Font f = {size, weight, tracking};
    return f;
}

int font_init(void);
void font_release(void);      /* il contesto GL è stato perso */
void font_set_bold_boost(int boost);

float font_ascent(Font f);
float font_line_height(Font f);
float font_width(Font f, const char *text, int length);
/* y è il bordo superiore della riga; restituisce la x finale. */
float font_draw(Font f, float x, float y, const char *text, int length, Color color);
float font_draw_gradient(Font f, float x, float y, const char *text, int length,
                         const Color *stops, int stop_count, float gx0, float gx1, float phase);

int utf8_next(const char *s, int length, int *index);
int utf8_prev(const char *s, int index);

/* Testo a capo automatico. Gli span permettono il grassetto in linea. */
typedef struct {
    const char *text;
    int length;
    Font font;
    Color color;
} TextSpan;

enum { ALIGN_LEFT = 0, ALIGN_CENTER = 1, ALIGN_RIGHT = 2 };
/* Disegna (draw=1) o misura (draw=0); restituisce l'altezza totale in dp. */
float text_flow(const TextSpan *spans, int count, float x, float y, float max_width, float line_height,
                int align, int draw);
float text_wrap(Font f, const char *text, float x, float y, float max_width, float line_height,
                Color color, int align, int draw);
/* Testo con \001...\002 per il grassetto (dai contenuti del sito). */
float text_rich(Font regular, Font bold, const char *text, float x, float y, float max_width,
                float line_height, Color color, Color bold_color, int draw);

#endif
