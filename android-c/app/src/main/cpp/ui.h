#ifndef CRONOTOOLS_UI_H
#define CRONOTOOLS_UI_H

#include "font.h"
#include "gfx.h"
#include "icons.h"

/* ---------- tema e impostazioni (come il menu Impostazioni del sito) ---------- */

typedef struct {
    Color bg, surface, input, text, text2, text3, accent, on_accent, border;
    int dark;
} Palette;

#define THEME_COUNT 17
typedef struct {
    const char *id;
    const char *name;
    uint32_t bg, surface, input, text, text2, accent;
    float text2_alpha;
} ThemeDef;
extern const ThemeDef themes[THEME_COUNT];

typedef struct {
    int theme;
    int glass;
    int glass_opacity;   /* 0..100 */
    int minimal;
    int bottom_bar;
    int transparency, borders, bold, saturated, monochrome, motion, contrast;
    int auto_update;     /* controlla le release su GitHub all'avvio */
} Settings;

extern Palette P;
extern Settings S;
/* CronoGlass è attivo solo fuori dalla modalità minimale, come sul sito */
#define GLASS_ON (S.glass && !S.minimal)

void ui_apply_settings(void);   /* ricalcola palette, aurora e font dopo un cambio */
void ui_aurora_theme(AuroraTheme *out);

/* ---------- input ---------- */

typedef struct {
    float x, y, sx, sy, dx, dy, vy;
    int down, pressed, released, tap, dragging, used;
    double down_time;
} Pointer;

enum { KEY_BACKSPACE = -1, KEY_ENTER = -2 };

typedef struct {
    Pointer p;
    float time, dt;
    float w, h;
    float inset[4];      /* top right bottom left */
    float ime;
    int focus;           /* id del campo di testo attivo */
    float focus_y, focus_h;  /* posizione sullo schermo del campo attivo, in questo frame */
    int focus_seen;
    int focus_reveal;        /* da mostrare sopra la tastiera appena si apre */
    float reveal_since;      /* da quando la tastiera è aperta per questo campo (-1: non ancora) */
    int keys[64];
    int key_count;
    int back;
    int capture;         /* id del controllo che ha preso il puntatore (cursori) */
    int layer;
    int animate;         /* 0 con "Riduci movimento" */
    int dirty;           /* serve un altro frame */
} Ui;
extern Ui ui;
/* Tipo di tastiera per il prossimo ui_field su una riga: 0 testo, 2 numeri. */
extern int ui_next_field_kind;

void ui_frame_begin(void);
void ui_frame_end(void);
void ui_pointer_down(float x, float y, double time);
void ui_pointer_move(float x, float y, double time);
void ui_pointer_up(float x, float y, double time);
void ui_key(int codepoint);

/* livelli: i rettangoli registrati da un livello alto bloccano i tocchi sotto */
void ui_set_layer(int layer);
void ui_block(float x, float y, float w, float h);
void ui_push_offset(float dx, float dy);
void ui_pop_offset(void);
void ui_push_clip(float x, float y, float w, float h);
void ui_pop_clip(void);

int ui_hover(float x, float y, float w, float h);
int ui_pressing(float x, float y, float w, float h);
int ui_clicked(float x, float y, float w, float h);

/* ---------- scorrimento ---------- */

typedef struct {
    float y, vel, content, view;
    int active;
} Scroll;
void ui_scroll_begin(Scroll *s, float x, float y, float w, float h);
void ui_scroll_end(Scroll *s, float content_height);
void ui_scroll_to(Scroll *s, float y);

/* ---------- font ---------- */

Font F(float size, int weight);
Font FT(float size, int weight, float tracking);
float ui_text(Font f, float x, float y, const char *text, Color c);
float ui_text_center(Font f, float cx, float y, const char *text, Color c);
float ui_text_right(Font f, float rx, float y, const char *text, Color c);
float ui_para(Font f, const char *text, float x, float y, float w, float line, Color c);
float ui_para_measure(Font f, const char *text, float w, float line);
void ui_text_fit(Font f, float x, float y, float w, const char *text, Color c);  /* tronca con … */

/* ---------- superfici e controlli ---------- */

Color ui_tint(Color c, float alpha);
void ui_glass(float x, float y, float w, float h, float r);
void ui_glass_level(float x, float y, float w, float h, float r, float extra);
void ui_glass_strong(float x, float y, float w, float h, float r);
void ui_card(float x, float y, float w, float h, float r);
void ui_icon_tile(IconId icon, Color bg, float x, float y, float size, float radius);
void ui_badge_text(const char *text, Color bg, float x, float y, float size, float radius);

int ui_button(const char *label, IconId icon, float x, float y, float w, float h);       /* primario */
int ui_button_ghost(const char *label, IconId icon, float x, float y, float w, float h); /* vetro */
int ui_link(const char *label, float x, float y, Color c);                               /* testo cliccabile */
int ui_chip(const char *label, int selected, float x, float y, float w, float h);
int ui_icon_button(IconId icon, float x, float y, float size);
int ui_toggle(int *value, float x, float y);
int ui_slider(int id, float *value, float min, float max, float step, float x, float y, float w);
int ui_row_button(float x, float y, float w, float h);  /* area cliccabile con evidenza */
/* Campo di testo: restituisce 1 quando il contenuto cambia. */
int ui_field(int id, char *buffer, int capacity, const char *placeholder, float x, float y, float w, float h, int multiline);
int ui_select(int id, const char *const *options, int count, int *value, float x, float y, float w, float h);
/* Griglia di chip: restituisce l'altezza usata. */
float ui_chip_grid(const char *const *labels, int count, int *value, float x, float y, float w, int cols);

void ui_toast(const char *message);
void ui_overlays(void);   /* menu a tendina, avvisi: da chiamare per ultimo */
int ui_overlay_open(void);
void ui_unfocus(void);

/* animazioni morbide */
float ui_spring(float *value, float *velocity, float target, float stiffness, float damping);
float ui_approach(float *value, float target, float speed);
float ease_out(float t);

#endif
