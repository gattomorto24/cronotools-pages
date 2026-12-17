#ifndef CRONOTOOLS_APP_H
#define CRONOTOOLS_APP_H

#include "content.h"
#include "imaging.h"
#include "platform.h"
#include "ui.h"

typedef enum {
    PG_HOME, PG_TOOLS, PG_KIT, PG_CONVERT, PG_RESIZE, PG_CROP, PG_ROTATE, PG_FLIP, PG_FILTERS,
    PG_COLOR, PG_VIDEO, PG_QR, PG_INFO, PG_TERMS, PG_FAQ, PG_GUIDE, PG_COUNT
} PageId;

/* I nove strumenti principali, nell'ordine di js/home.js. */
enum { T_CONVERT, T_RESIZE, T_QR, T_CROP, T_ROTATE, T_FLIP, T_FILTERS, T_COLOR, T_VIDEO, T_COUNT };
typedef struct {
    const char *name;
    const char *hint;
    uint32_t color;
    IconId icon;
    PageId page;
} MainTool;
extern const MainTool main_tools[T_COUNT];

void app_frame(void);
int app_can_go_back(void);

/* navigazione */
void app_open(PageId page, int arg);
void app_back(void);
int app_page_arg(void);
void app_page_scroll_to(float y);
extern int app_usage_n[T_COUNT];
extern long long app_usage_t[T_COUNT];
void app_save(void);
void app_load(void);

/* layout della pagina corrente (in dp) */
typedef struct {
    float x, w;        /* colonna di contenuto */
    float top;         /* inizio del contenuto sotto la CronoBar */
    float bottom;      /* spazio da lasciare in fondo */
    float sticky;      /* altezza della barra azioni fissa (0 se assente) */
} Layout;
extern Layout L;

/* testo */
#define TXT_TITLE FT(34, 800, -0.03f)
#define TXT_BODY F(16, 400)
#define TXT_SMALL F(13, 400)
float section_title(const char *text, float y);
float label_caps(const char *text, float x, float y, Color c);
float page_header(const char *title, const char *subtitle, float y);
/* Modalità minimale (stile iOS come sul sito): titolo grande che scorrendo
   finisce nel titolo piccolo della barra; tab bar in basso sui telefoni. */
float large_title(const char *title, float y);
float app_tabbar_height(void);
Color tool_color(uint32_t rgb);

/* galleria: scelta di file dal dispositivo */
#define GALLERY_MAX 400
void gallery_open(int owner, int video, int multiple);
/* Restituisce quanti elementi sono stati scelti per owner (una volta sola). */
int gallery_take(int owner, MediaItem *items, int capacity);
void gallery_draw(void);
int gallery_is_open(void);
void gallery_close(void);

/* foglio colori */
void color_sheet_open(unsigned char *rgb, const char *title);
void color_sheet_draw(void);
int color_sheet_is_open(void);

/* pagine (disegnano dentro lo scorrimento, y = inizio, restituiscono la fine) */
float page_home(float y);
float page_tools(float y);
float page_kit(float y);
float page_article(float y, PageId which);
float page_convert(float y);
float page_image_tool(float y, PageId which);
float page_video(float y);
float page_qr(float y);
/* barra azioni fissa delle pagine strumento */
void tools_sticky(PageId which);
float tools_sticky_height(PageId which);
void tools_on_enter(PageId which);
void pages_on_enter(PageId page, int arg);
void tools_gl_lost(void);
void tools_free_all(void);

#endif
