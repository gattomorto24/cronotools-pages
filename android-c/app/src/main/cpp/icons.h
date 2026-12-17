#ifndef CRONOTOOLS_ICONS_H
#define CRONOTOOLS_ICONS_H

#include "gfx.h"

/* Icone a tratto prese dagli SVG del sito (viewBox 24x24, tratto 2, estremi tondi). */
typedef enum {
    ICON_MENU, ICON_GEAR, ICON_CLOSE, ICON_CONVERT, ICON_RESIZE, ICON_CROP, ICON_ROTATE, ICON_FLIP,
    ICON_FILTERS, ICON_COLOR, ICON_VIDEO, ICON_QR, ICON_CODE, ICON_LOCK, ICON_GIFT, ICON_USER,
    ICON_STAR, ICON_INFO, ICON_FILE, ICON_BAG, ICON_GRID, ICON_UPLOAD, ICON_CHEVRON, ICON_ARROW_RIGHT,
    ICON_ARROW_LEFT, ICON_SEARCH, ICON_PLUS, ICON_MINUS, ICON_CHECK, ICON_DOWNLOAD, ICON_COPY,
    ICON_HOME, ICON_TOOLBOX, ICON_SPROUT, ICON_HELP, ICON_ROTATE_RIGHT, ICON_PLAY, ICON_PASTE,
    ICON_TEXT, ICON_IMAGE, ICON_LINK, ICON_SHARE, ICON_TRASH, ICON_COUNT
} IconId;
#define ICON_NONE ((IconId)-1)

void icon_draw(IconId id, float x, float y, float size, float stroke, Color color);
/* Disegna un path SVG arbitrario: box = lato del viewBox (quadrato). */
void svg_path_draw(const char *d, float x, float y, float scale, float stroke, Color color);
/* Logo CronoTools animato: viewBox 120x130. */
void logo_draw(float x, float y, float width, float time, Color ink, Color accent, int animate);

#endif
