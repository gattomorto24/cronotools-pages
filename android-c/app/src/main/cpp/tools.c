/* Pagine strumento: le sei per le immagini, Converti, Taglia video e QR Code. */
#include "app.h"
#include "media.h"
#include "qr.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { OWNER_IMAGE = 1, OWNER_CONVERT = 2, OWNER_VIDEO = 3, OWNER_LOGO = 4 };
#define EDIT_MAX 4096
#define PREVIEW_MAX 900

static const char *const FORMAT_LABELS[3] = {"PNG", "JPG", "WEBP"};

static void tex_set(GLuint *t, const Image *img) {
    gfx_texture_free(t);
    if (img && img->px) *t = gfx_texture_rgba(img->px, img->w, img->h, 1);
}

/* ---------- editor condiviso dalle pagine immagine ---------- */

static struct {
    PageId page;
    int loaded;
    MediaItem item;
    Image src, small, out;
    GLuint tex_small, tex_out;
    int out_valid;
    int format;
    /* ridimensiona */
    char wbuf[8], hbuf[8];
    int rw, rh, lock, percent, preset;
    /* ritaglia */
    int ratio;
    float cx, cy, cw, ch;
    /* ruota */
    float angle, shown_angle;
    /* specchia */
    int flip_h, flip_v;
    /* filtri */
    int style;
    float bright, contrast, sat, blur, sepia;
    /* colora */
    unsigned char color[3];
    int transparent;
} E;

static void editor_params_reset(void) {
    E.format = 0;
    E.lock = 1;
    E.percent = 3;
    E.preset = -1;
    E.ratio = 0;
    E.cx = E.cy = 0.0f;
    E.cw = E.ch = 1.0f;
    E.angle = 0;
    E.shown_angle = 9999;
    E.flip_h = E.flip_v = 0;
    E.style = 0;
    E.bright = E.contrast = E.sat = 100;
    E.blur = 0;
    E.sepia = 0;
    E.color[0] = 0x00; E.color[1] = 0x7a; E.color[2] = 0xff;
    if (E.loaded) {
        E.rw = E.src.w;
        E.rh = E.src.h;
        snprintf(E.wbuf, sizeof(E.wbuf), "%d", E.rw);
        snprintf(E.hbuf, sizeof(E.hbuf), "%d", E.rh);
    }
    E.out_valid = 0;
}

static void editor_free(void) {
    img_free(&E.src);
    img_free(&E.small);
    img_free(&E.out);
    gfx_texture_free(&E.tex_small);
    gfx_texture_free(&E.tex_out);
    E.loaded = 0;
    E.out_valid = 0;
}

static void editor_refresh_small(void) {
    img_free(&E.small);
    img_fit(&E.src, PREVIEW_MAX, &E.small);
    tex_set(&E.tex_small, &E.small);
    E.out_valid = 0;
}

static int editor_load(const MediaItem *item) {
    char msg[200];
    Image img;
    int ow, oh;
    if (!media_decode_image(item->uri, EDIT_MAX, &img, &ow, &oh, msg, sizeof(msg))) {
        ui_toast(msg);
        return 0;
    }
    editor_free();
    E.src = img;
    E.item = *item;
    E.loaded = 1;
    E.transparent = img_has_transparency(&img);
    editor_refresh_small();
    editor_params_reset();
    return 1;
}

/* ---------- convertitore ---------- */

typedef struct {
    char name[200];
    long size;
    unsigned char *data;  /* file codificato */
    char *text;           /* Base64 */
    int failed;
    float copied;
} ConvResult;

static struct {
    MediaItem files[48];
    GLuint thumbs[48];
    int count, format;
    ConvResult results[48];
    int nresults;
} C;

static void convert_clear_results(void) {
    for (int i = 0; i < C.nresults; ++i) {
        free(C.results[i].data);
        free(C.results[i].text);
    }
    memset(C.results, 0, sizeof(C.results));
    C.nresults = 0;
}

static void convert_free(void) {
    convert_clear_results();
    for (int i = 0; i < C.count; ++i) gfx_texture_free(&C.thumbs[i]);
    C.count = 0;
}

/* ---------- video ---------- */

static struct {
    int loaded;
    MediaItem item;
    float start, end, duration;
    GLuint frame;
    int frame_w, frame_h;
    float frame_at, wanted_at;
    double changed;
} V;

/* ---------- QR ---------- */

static struct {
    int type, auth, dots, corners;
    char data[1024], ssid[128], pass[128];
    unsigned char fg[3], bg[3];
    Image logo;
    char last_key[1400];
    CtQr qr;
    int ok;
    GLuint tex;
    unsigned char *pixels;
    double changed;
    int needs;
    int init;
} Q;

void tools_gl_lost(void) {
    E.tex_small = E.tex_out = 0;
    for (int i = 0; i < 48; ++i) C.thumbs[i] = 0;
    V.frame = 0;
    Q.tex = 0;
    if (E.loaded) E.out_valid = 0;
}

void tools_free_all(void) {
    editor_free();
    convert_free();
    gfx_texture_free(&V.frame);
    gfx_texture_free(&Q.tex);
}

void tools_on_enter(PageId which) {
    pages_on_enter(which, app_page_arg());
    switch (which) {
    case PG_RESIZE: case PG_CROP: case PG_ROTATE: case PG_FLIP: case PG_FILTERS: case PG_COLOR:
        if (E.page != which) {
            editor_free();
            E.page = which;
        }
        break;
    case PG_CONVERT:
        if (app_page_arg() == 4) C.format = 4;
        break;
    default:
        break;
    }
}

/* ---------- disegno comune ---------- */

static float upload_card(float y, const char *title, const char *formats, int owner, int video, int multiple) {
    float h = 230;
    ui_card(L.x, y, L.w, h, 28);
    if (ui_row_button(L.x, y, L.w, h)) gallery_open(owner, video, multiple);
    gfx_rrect_border(L.x + 10, y + 10, L.w - 20, h - 20, 20, 1.5f, col_alpha(P.accent, 0.45f));
    gfx_circle(L.x + L.w * 0.5f, y + 58, 30, col_alpha(P.accent, 0.16f));
    icon_draw(video ? ICON_VIDEO : ICON_UPLOAD, L.x + L.w * 0.5f - 15, y + 43, 30, 2.2f, P.accent);
    ui_text_center(F(19, 750), L.x + L.w * 0.5f, y + 102, title, P.text);
    ui_text_center(F(14, 450), L.x + L.w * 0.5f, y + 130, formats, P.text2);
    Font pf = F(15, 700);
    float pw = font_width(pf, "Scegli dal dispositivo", -1) + 40;
    gfx_rrect(L.x + (L.w - pw) * 0.5f, y + 164, pw, 42, 21, P.accent);
    ui_text_center(pf, L.x + L.w * 0.5f, y + 164 + (42 - font_line_height(pf)) * 0.5f, "Scegli dal dispositivo", P.on_accent);
    y += h + 14;
    y += ui_para(F(13.5f, 450), "Scegli il file dalla galleria del dispositivo. Tutto resta sul tuo dispositivo.", L.x + 4, y, L.w - 8, 19, P.text2);
    return y + 20;
}

static float file_bar(float y, const char *name, const char *info, const char *change, int owner, int video) {
    float h = 64;
    ui_card(L.x, y, L.w, h, 22);
    Font cf = F(15, 700);
    float lw = font_width(cf, change, -1);
    ui_text_fit(F(15.5f, 700), L.x + 18, y + 12, L.w - lw - 60, name, P.text);
    ui_text_fit(F(13, 450), L.x + 18, y + 36, L.w - lw - 60, info, P.text2);
    if (ui_link(change, L.x + L.w - lw - 18, y + (h - font_line_height(cf)) * 0.5f, P.accent)) gallery_open(owner, video, 0);
    return y + h + 12;
}

static void checker(float x, float y, float w, float h) {
    gfx_rect(x, y, w, h, col_hex(0xffffff, 1));
    const float s = 10;
    Color c = col_hex(0xe5e5ea, 1);
    for (float yy = 0; yy < h; yy += s)
        for (float xx = ((int)(yy / s) % 2) * s; xx < w; xx += 2 * s)
            gfx_rect(x + xx, y + yy, fminf(s, w - xx), fminf(s, h - yy), c);
}

/* Restituisce il rettangolo dell'immagine adattata dentro il riquadro. */
static void fit_rect(int iw, int ih, float x, float y, float w, float h, float out[4]) {
    float k = fminf(w / iw, h / ih);
    float dw = iw * k, dh = ih * k;
    out[0] = x + (w - dw) * 0.5f;
    out[1] = y + (h - dh) * 0.5f;
    out[2] = dw;
    out[3] = dh;
}

static float group_begin(const char *label, float y, float inner_h) {
    ui_card(L.x, y, L.w, inner_h + 62, 26);
    label_caps(label, L.x + 20, y + 20, P.text2);
    return y + 46;
}

static float format_group(float y, int *format) {
    float iy = group_begin("Formato file", y, 42);
    ui_chip_grid(FORMAT_LABELS, 3, format, L.x + 20, iy, L.w - 40, 3);
    return y + 42 + 62 + 14;
}

static void sticky_frame(float *x, float *y, float *w) {
    float h = 72;
    int bottom = S.bottom_bar && !S.minimal;
    *w = fminf(ui.w - 20, 680);
    *x = (ui.w - *w) * 0.5f;
    *y = ui.h - ui.inset[2] - (bottom ? 80 : 10) - h - ui.ime;
    if (app_tabbar_height() > 0 && ui.ime <= 0) *y = ui.h - app_tabbar_height() - 8 - h;
}

float tools_sticky_height(PageId which) {
    switch (which) {
    case PG_RESIZE: case PG_CROP: case PG_ROTATE: case PG_FLIP: case PG_FILTERS: case PG_COLOR:
        return E.loaded && E.page == which ? 90 : 0;
    case PG_CONVERT: return C.count ? 90 : 0;
    case PG_VIDEO: return V.loaded ? 90 : 0;
    case PG_QR: return 90;
    default: return 0;
    }
}

/* ---------- elaborazione ---------- */

static const FilterParams *filter_params(float blur_scale) {
    static FilterParams fp;
    fp.brightness = E.bright;
    fp.contrast = E.contrast;
    fp.saturate = E.sat;
    fp.sepia = E.sepia;
    fp.blur = E.blur * blur_scale;
    return &fp;
}

/* Applica l'effetto della pagina a src (anteprima o originale). */
static int process(const Image *src, Image *dst, float scale, PageId page) {
    switch (page) {
    case PG_RESIZE: {
        int w = (int)lroundf(E.rw * scale), h = (int)lroundf(E.rh * scale);
        return img_resize(src, w < 1 ? 1 : w, h < 1 ? 1 : h, dst);
    }
    case PG_CROP: {
        int x = (int)lroundf(E.cx * src->w), y = (int)lroundf(E.cy * src->h);
        int w = (int)lroundf(E.cw * src->w), h = (int)lroundf(E.ch * src->h);
        return img_crop(src, x, y, w < 1 ? 1 : w, h < 1 ? 1 : h, dst);
    }
    case PG_ROTATE: return img_rotate(src, E.angle, dst);
    case PG_FLIP: return img_flip(src, E.flip_h, E.flip_v, dst);
    case PG_FILTERS: return img_filter(src, filter_params(scale), dst);
    case PG_COLOR: return img_colorize(src, E.color, dst);
    default: return img_copy(src, dst);
    }
}

static void editor_update_preview(void) {
    if (!E.loaded || E.out_valid) return;
    PageId p = E.page;
    if (p == PG_ROTATE || p == PG_FILTERS || p == PG_COLOR) {
        Image tmp;
        float scale = (float)E.small.w / E.src.w;
        if (process(&E.small, &tmp, scale, p)) {
            img_free(&E.out);
            E.out = tmp;
            tex_set(&E.tex_out, &E.out);
        }
    }
    E.out_valid = 1;
}

static void editor_download(void) {
    if (!E.loaded) return;
    Image out;
    if (!process(&E.src, &out, 1.0f, E.page)) {
        ui_toast("Memoria insufficiente per elaborare l’immagine.");
        return;
    }
    char base[160], name[200], msg[300];
    media_base_name(E.item.name, base, sizeof(base));
    const char *suffix = E.page == PG_RESIZE ? "ridimensionata" : E.page == PG_CROP ? "ritagliata" :
                         E.page == PG_ROTATE ? "ruotata" : E.page == PG_FLIP ? "specchiata" :
                         E.page == PG_FILTERS ? "filtri" : "colorata";
    snprintf(name, sizeof(name), "%s-%s", base, suffix);
    int format = E.page == PG_COLOR ? SAVE_PNG : E.format;
    media_save_image(&out, format, name, msg, sizeof(msg));
    img_free(&out);
    ui_toast(msg);
}

/* ---------- pagine immagine ---------- */

static const char *page_title(PageId p) {
    switch (p) {
    case PG_RESIZE: return "Ridimensiona";
    case PG_CROP: return "Ritaglia";
    case PG_ROTATE: return "Ruota";
    case PG_FLIP: return "Specchia";
    case PG_FILTERS: return "Filtri";
    default: return "Colora";
    }
}

static const char *page_subtitle(PageId p) {
    switch (p) {
    case PG_RESIZE: return "Scrivi le misure o scegli un formato pronto.";
    case PG_CROP: return "Trascina il riquadro sulla parte che vuoi tenere.";
    case PG_ROTATE: return "Gira la foto di 90° o di qualsiasi angolo.";
    case PG_FLIP: return "Capovolgi l’immagine in orizzontale o in verticale.";
    case PG_FILTERS: return "Scegli uno stile, poi regola a piacere.";
    default: return "Ricolora icone e loghi con sfondo trasparente.";
    }
}

static void crop_apply_ratio(void) {
    static const float ratios[5] = {0, 1, 4.0f / 3, 16.0f / 9, 9.0f / 16};
    float r = ratios[E.ratio];
    if (r <= 0) return;
    float iw = (float)E.src.w, ih = (float)E.src.h;
    float w = iw * 0.9f, h = w / r;
    if (h > ih * 0.9f) { h = ih * 0.9f; w = h * r; }
    E.cw = w / iw;
    E.ch = h / ih;
    E.cx = (1 - E.cw) * 0.5f;
    E.cy = (1 - E.ch) * 0.5f;
}

static void crop_interact(const float rect[4]) {
    float hx[4] = {E.cx, E.cx + E.cw, E.cx, E.cx + E.cw}, hy[4] = {E.cy, E.cy, E.cy + E.ch, E.cy + E.ch};
    float bx = rect[0] + E.cx * rect[2], by = rect[1] + E.cy * rect[3];
    float bw = E.cw * rect[2], bh = E.ch * rect[3];
    if (ui.p.pressed && !ui.capture) {
        for (int i = 0; i < 4; ++i) {
            float px = rect[0] + hx[i] * rect[2], py = rect[1] + hy[i] * rect[3];
            if (ui_hover(px - 26, py - 26, 52, 52)) { ui.capture = 301 + i; break; }
        }
        if (!ui.capture && ui_hover(bx, by, bw, bh)) ui.capture = 300;
    }
    if (ui.capture < 300 || ui.capture > 304 || !ui.p.down) return;
    float dx = ui.p.dx / rect[2], dy = ui.p.dy / rect[3];
    static const float ratios[5] = {0, 1, 4.0f / 3, 16.0f / 9, 9.0f / 16};
    float ratio = ratios[E.ratio];
    const float min = 0.05f;
    if (ui.capture == 300) {
        E.cx = fminf(fmaxf(E.cx + dx, 0), 1 - E.cw);
        E.cy = fminf(fmaxf(E.cy + dy, 0), 1 - E.ch);
    } else {
        int h = ui.capture - 301;
        float x0 = E.cx, y0 = E.cy, x1 = E.cx + E.cw, y1 = E.cy + E.ch;
        if (h == 0 || h == 2) x0 += dx; else x1 += dx;
        if (h == 0 || h == 1) y0 += dy; else y1 += dy;
        x0 = fmaxf(0, x0); y0 = fmaxf(0, y0); x1 = fminf(1, x1); y1 = fminf(1, y1);
        if (x1 - x0 < min) { if (h == 0 || h == 2) x0 = x1 - min; else x1 = x0 + min; }
        if (y1 - y0 < min) { if (h == 0 || h == 1) y0 = y1 - min; else y1 = y0 + min; }
        if (ratio > 0) {
            float iw = (float)E.src.w, ih = (float)E.src.h;
            float wpx = (x1 - x0) * iw, hpx = wpx / ratio;
            if (h == 0 || h == 1) y0 = y1 - hpx / ih; else y1 = y0 + hpx / ih;
            if (y0 < 0 || y1 > 1) {
                if (y0 < 0) y0 = 0;
                if (y1 > 1) y1 = 1;
                hpx = (y1 - y0) * ih;
                wpx = hpx * ratio;
                if (h == 0 || h == 2) x0 = x1 - wpx / iw; else x1 = x0 + wpx / iw;
            }
        }
        E.cx = x0; E.cy = y0; E.cw = x1 - x0; E.ch = y1 - y0;
    }
    ui.dirty = 1;
}

static float image_stage(float y) {
    float sh = fminf(L.w * 0.9f, 420);
    ui_card(L.x, y, L.w, sh, 28);
    float pad = 14, r[4];
    PageId p = E.page;
    editor_update_preview();
    if (p == PG_RESIZE) {
        /* anteprima delle proporzioni finali */
        fit_rect(E.rw > 0 ? E.rw : 1, E.rh > 0 ? E.rh : 1, L.x + pad, y + pad, L.w - pad * 2, sh - pad * 2, r);
        checker(r[0], r[1], r[2], r[3]);
        gfx_image(E.tex_small, r[0], r[1], r[2], r[3], 0, 0, 1, 1, 0, col_hex(0xffffff, 1));
    } else if ((p == PG_ROTATE || p == PG_FILTERS || p == PG_COLOR) && E.tex_out && E.out.px) {
        fit_rect(E.out.w, E.out.h, L.x + pad, y + pad, L.w - pad * 2, sh - pad * 2, r);
        checker(r[0], r[1], r[2], r[3]);
        gfx_image(E.tex_out, r[0], r[1], r[2], r[3], 0, 0, 1, 1, 0, col_hex(0xffffff, 1));
    } else {
        fit_rect(E.small.w, E.small.h, L.x + pad, y + pad, L.w - pad * 2, sh - pad * 2, r);
        checker(r[0], r[1], r[2], r[3]);
        float u0 = E.flip_h && p == PG_FLIP ? 1 : 0, v0 = E.flip_v && p == PG_FLIP ? 1 : 0;
        gfx_image(E.tex_small, r[0], r[1], r[2], r[3], u0, v0, 1 - u0, 1 - v0, 0, col_hex(0xffffff, 1));
        if (p == PG_CROP) {
            crop_interact(r);
            float bx = r[0] + E.cx * r[2], by = r[1] + E.cy * r[3], bw = E.cw * r[2], bh = E.ch * r[3];
            Color shade = col_rgba(0, 0, 0, 0.5f);
            gfx_rect(r[0], r[1], r[2], by - r[1], shade);
            gfx_rect(r[0], by + bh, r[2], r[1] + r[3] - by - bh, shade);
            gfx_rect(r[0], by, bx - r[0], bh, shade);
            gfx_rect(bx + bw, by, r[0] + r[2] - bx - bw, bh, shade);
            gfx_rrect_border(bx, by, bw, bh, 0, 2, col_hex(0xffffff, 1));
            for (int k = 1; k < 3; ++k) {
                gfx_rect(bx + bw * k / 3, by, 1, bh, col_rgba(1, 1, 1, 0.45f));
                gfx_rect(bx, by + bh * k / 3, bw, 1, col_rgba(1, 1, 1, 0.45f));
            }
            float hxs[4] = {bx, bx + bw, bx, bx + bw}, hys[4] = {by, by, by + bh, by + bh};
            for (int k = 0; k < 4; ++k) {
                gfx_circle(hxs[k], hys[k], 9, col_hex(0xffffff, 1));
                gfx_ring(hxs[k], hys[k], 9, 2, P.accent);
            }
        }
    }
    return y + sh + 14;
}

static float resize_panel(float y) {
    float iw = L.w - 40, x = L.x + 20;
    /* dimensioni */
    int warn = !E.lock && E.rw > 0 && E.rh > 0 &&
               fabsf((float)E.rw / E.rh - (float)E.src.w / E.src.h) > 0.01f;
    float warn_h = warn ? ui_para_measure(F(13, 500), "Le proporzioni sono diverse dall’originale: l’immagine verrà deformata.", iw, 18) + 12 : 0;
    float gy = group_begin("Dimensioni in pixel", y, 24 + 52 + 14 + 44 + warn_h);
    float fw = (iw - 12) / 2;
    font_draw(F(13, 600), x, gy, "Larghezza", -1, P.text2);
    font_draw(F(13, 600), x + fw + 12, gy, "Altezza", -1, P.text2);
    gy += 24;
    ui_next_field_kind = 2;
    if (ui_field(401, E.wbuf, sizeof(E.wbuf), "1", x, gy, fw, 52, 0)) {
        int v = atoi(E.wbuf);
        if (v > 12000) { v = 12000; snprintf(E.wbuf, sizeof(E.wbuf), "%d", v); }
        if (v >= 1) {
            E.rw = v;
            if (E.lock) {
                E.rh = (int)lroundf(v * (float)E.src.h / E.src.w);
                if (E.rh < 1) E.rh = 1;
                snprintf(E.hbuf, sizeof(E.hbuf), "%d", E.rh);
            }
            E.percent = -1;
            E.preset = -1;
        }
    }
    ui_next_field_kind = 2;
    if (ui_field(402, E.hbuf, sizeof(E.hbuf), "1", x + fw + 12, gy, fw, 52, 0)) {
        int v = atoi(E.hbuf);
        if (v > 12000) { v = 12000; snprintf(E.hbuf, sizeof(E.hbuf), "%d", v); }
        if (v >= 1) {
            E.rh = v;
            if (E.lock) {
                E.rw = (int)lroundf(v * (float)E.src.w / E.src.h);
                if (E.rw < 1) E.rw = 1;
                snprintf(E.wbuf, sizeof(E.wbuf), "%d", E.rw);
            }
            E.percent = -1;
            E.preset = -1;
        }
    }
    gy += 52 + 14;
    Font lf = F(15, 650);
    float lw = font_width(lf, "Mantieni le proporzioni", -1) + 64;
    if (ui_chip("", E.lock, x, gy, lw, 44)) {
        E.lock = !E.lock;
        if (E.lock) {
            E.rh = (int)lroundf(E.rw * (float)E.src.h / E.src.w);
            snprintf(E.hbuf, sizeof(E.hbuf), "%d", E.rh);
        }
    }
    Color lc = E.lock ? P.on_accent : P.text;
    icon_draw(ICON_LOCK, x + 16, gy + 12, 20, 2.2f, lc);
    font_draw(lf, x + 46, gy + (44 - font_line_height(lf)) * 0.5f, "Mantieni le proporzioni", -1, lc);
    gy += 44 + 12;
    if (warn) ui_para(F(13, 500), "Le proporzioni sono diverse dall’originale: l’immagine verrà deformata.", x, gy, iw, 18, col_hex(0xff9500, 1));
    y += 24 + 52 + 14 + 44 + warn_h + 62 + 14;

    /* percentuale */
    static const char *const pct[4] = {"25%", "50%", "75%", "100%"};
    gy = group_begin("In percentuale", y, 42);
    int before = E.percent;
    ui_chip_grid(pct, 4, &E.percent, x, gy, iw, 4);
    if (E.percent != before && E.percent >= 0) {
        float k = (E.percent + 1) * 0.25f;
        E.rw = (int)lroundf(E.src.w * k);
        E.rh = (int)lroundf(E.src.h * k);
        if (E.rw < 1) E.rw = 1;
        if (E.rh < 1) E.rh = 1;
        snprintf(E.wbuf, sizeof(E.wbuf), "%d", E.rw);
        snprintf(E.hbuf, sizeof(E.hbuf), "%d", E.rh);
        E.preset = -1;
    }
    y += 42 + 62 + 14;

    /* formati pronti */
    static const char *const pname[6] = {"Post", "Storia", "Full HD", "Link", "Copertina X", "4K"};
    static const char *const psize[6] = {"1080×1080", "1080×1920", "1920×1080", "1200×630", "1500×500", "3840×2160"};
    static const int pw[6] = {1080, 1080, 1920, 1200, 1500, 3840}, ph[6] = {1080, 1920, 1080, 630, 500, 2160};
    float cw = (iw - 10) / 2, chh = 58;
    gy = group_begin("Formati pronti", y, 3 * chh + 20);
    for (int i = 0; i < 6; ++i) {
        float cx = x + (i % 2) * (cw + 10), cy = gy + (i / 2) * (chh + 10);
        int sel = E.preset == i;
        if (ui_chip("", sel, cx, cy, cw, chh)) {
            E.preset = i;
            E.percent = -1;
            E.lock = 0;
            E.rw = pw[i];
            E.rh = ph[i];
            snprintf(E.wbuf, sizeof(E.wbuf), "%d", E.rw);
            snprintf(E.hbuf, sizeof(E.hbuf), "%d", E.rh);
        }
        ui_text_center(F(15, 700), cx + cw * 0.5f, cy + 9, pname[i], sel ? P.on_accent : P.text);
        ui_text_center(F(12.5f, 500), cx + cw * 0.5f, cy + 31, psize[i], sel ? col_alpha(P.on_accent, 0.8f) : P.text2);
    }
    y += 3 * chh + 20 + 62 + 14;
    return format_group(y, &E.format);
}

static float crop_panel(float y) {
    static const char *const ratios[5] = {"Libero", "1:1", "4:3", "16:9", "9:16"};
    float gy = group_begin("Proporzioni", y, 42 * 2 + 8);
    int before = E.ratio;
    ui_chip_grid(ratios, 5, &E.ratio, L.x + 20, gy, L.w - 40, 3);
    if (E.ratio != before) crop_apply_ratio();
    y += 42 * 2 + 8 + 62 + 14;
    gy = group_begin("Ruota", y, 42);
    float bw = (L.w - 50) / 2;
    int turn = 0;
    if (ui_chip("Sinistra", 0, L.x + 20, gy, bw, 42)) turn = -90;
    if (ui_chip("Destra", 0, L.x + 30 + bw, gy, bw, 42)) turn = 90;
    if (turn) {
        Image r;
        if (img_rotate(&E.src, (float)turn, &r)) {
            img_free(&E.src);
            E.src = r;
            editor_refresh_small();
            float cx = E.cx, cy = E.cy, cw = E.cw, ch = E.ch;
            if (turn == 90) { E.cx = 1 - cy - ch; E.cy = cx; }
            else { E.cx = cy; E.cy = 1 - cx - cw; }
            E.cw = ch;
            E.ch = cw;
            if (E.ratio) crop_apply_ratio();
        }
    }
    y += 42 + 62 + 14;
    char info[64];
    snprintf(info, sizeof(info), "%d × %d px", (int)lroundf(E.cw * E.src.w), (int)lroundf(E.ch * E.src.h));
    ui_text_center(F(14, 600), L.x + L.w * 0.5f, y - 4, info, P.text2);
    y += 30;
    return format_group(y, &E.format);
}

static float rotate_panel(float y) {
    static const char *const quick[3] = {"Sinistra", "Destra", "180°"};
    float gy = group_begin("Rotazione rapida", y, 42);
    int pick = -1;
    ui_chip_grid(quick, 3, &pick, L.x + 20, gy, L.w - 40, 3);
    if (pick >= 0) {
        E.angle += pick == 0 ? -90 : pick == 1 ? 90 : 180;
        while (E.angle > 180) E.angle -= 360;
        while (E.angle < -180) E.angle += 360;
        E.out_valid = 0;
    }
    y += 42 + 62 + 14;
    gy = group_begin("Angolo preciso", y, 40);
    char v[16];
    snprintf(v, sizeof(v), "%d°", (int)lroundf(E.angle));
    ui_text_right(F(15, 700), L.x + L.w - 20, y + 18, v, P.text);
    if (ui_slider(410, &E.angle, -180, 180, 1, L.x + 22, gy + 4, L.w - 44)) E.out_valid = 0;
    y += 40 + 62 + 14;
    return format_group(y, &E.format);
}

static float flip_panel(float y) {
    float gy = group_begin("Direzione (puoi attivarle entrambe)", y, 42);
    float bw = (L.w - 50) / 2;
    if (ui_chip("Orizzontale", E.flip_h, L.x + 20, gy, bw, 42)) E.flip_h = !E.flip_h;
    if (ui_chip("Verticale", E.flip_v, L.x + 30 + bw, gy, bw, 42)) E.flip_v = !E.flip_v;
    y += 42 + 62 + 14;
    return format_group(y, &E.format);
}

static float filter_slider(float y, const char *label, float *value, float min, float max, float step, const char *unit, int id) {
    char v[16];
    if (step < 1) snprintf(v, sizeof(v), "%.1f%s", *value, unit);
    else snprintf(v, sizeof(v), "%d%s", (int)lroundf(*value), unit);
    for (char *p = v; *p; ++p) if (*p == '.') *p = ',';
    if (step < 1 && fmodf(*value, 1.0f) == 0) snprintf(v, sizeof(v), "%d%s", (int)*value, unit);
    font_draw(F(15, 650), L.x + 20, y, label, -1, P.text);
    ui_text_right(F(15, 700), L.x + L.w - 20, y, v, P.text2);
    if (ui_slider(id, value, min, max, step, L.x + 22, y + 26, L.w - 44)) {
        E.out_valid = 0;
        E.style = -1;
    }
    return y + 64;
}

static float filters_panel(float y) {
    static const char *const styles[6] = {"Normale", "B&N", "Seppia", "Vintage", "Cyber", "Caldo"};
    float gy = group_begin("Stili", y, 42 * 2 + 8);
    int before = E.style;
    ui_chip_grid(styles, 6, &E.style, L.x + 20, gy, L.w - 40, 3);
    if (E.style != before && E.style >= 0) {
        E.bright = E.contrast = E.sat = 100;
        E.blur = 0;
        E.sepia = 0;
        switch (E.style) {
        case 1: E.sat = 0; break;
        case 2: E.sepia = 85; break;
        case 3: E.contrast = 120; E.sat = 80; E.bright = 90; E.sepia = 25; break;
        case 4: E.contrast = 130; E.sat = 150; break;
        case 5: E.bright = 105; E.sat = 110; E.sepia = 20; break;
        default: break;
        }
        E.out_valid = 0;
    }
    y += 42 * 2 + 8 + 62 + 14;
    ui_card(L.x, y, L.w, 4 * 64 + 30, 26);
    float sy = y + 22;
    int style = E.style;
    sy = filter_slider(sy, "Luminosità", &E.bright, 0, 200, 1, "%", 420);
    sy = filter_slider(sy, "Contrasto", &E.contrast, 0, 200, 1, "%", 421);
    sy = filter_slider(sy, "Saturazione", &E.sat, 0, 200, 1, "%", 422);
    sy = filter_slider(sy, "Sfocatura", &E.blur, 0, 10, 0.5f, "px", 423);
    if (E.style == -1 && style >= 0) E.style = -1;
    y += 4 * 64 + 30 + 14;
    return format_group(y, &E.format);
}

static float color_panel(float y) {
    static const uint32_t swatches[8] = {0x007aff, 0x34c759, 0xff9500, 0xff3b30, 0xaf52de, 0x000000, 0xffffff, 0xffcc00};
    float gy = group_begin("Colori pronti", y, 44);
    float gap = 10, s = fminf(44, (L.w - 40 - gap * 7) / 8);
    uint32_t cur = (uint32_t)E.color[0] << 16 | (uint32_t)E.color[1] << 8 | E.color[2];
    for (int i = 0; i < 8; ++i) {
        float cx = L.x + 20 + i * (s + gap) + s * 0.5f, cy = gy + 22;
        gfx_circle(cx, cy, s * 0.5f, col_hex(swatches[i], 1));
        gfx_ring(cx, cy, s * 0.5f, 1, col_alpha(P.text, 0.25f));
        if (cur == swatches[i]) gfx_ring(cx, cy, s * 0.5f + 4, 2.5f, P.accent);
        if (ui_clicked(cx - s * 0.5f, cy - s * 0.5f, s, s)) {
            E.color[0] = (unsigned char)(swatches[i] >> 16);
            E.color[1] = (unsigned char)(swatches[i] >> 8);
            E.color[2] = (unsigned char)swatches[i];
            E.out_valid = 0;
        }
    }
    y += 44 + 62 + 14;
    gy = group_begin("Colore personalizzato", y, 50);
    static unsigned char last[3];
    gfx_rrect(L.x + 20, gy, 80, 50, 14, col_rgba(E.color[0] / 255.0f, E.color[1] / 255.0f, E.color[2] / 255.0f, 1));
    gfx_rrect_border(L.x + 20, gy, 80, 50, 14, 1, col_alpha(P.text, 0.3f));
    char hex[16];
    snprintf(hex, sizeof(hex), "#%02x%02x%02x", E.color[0], E.color[1], E.color[2]);
    font_draw(F(16, 650), L.x + 116, gy + 14, hex, -1, P.text);
    if (ui_clicked(L.x + 20, gy, L.w - 40, 50)) color_sheet_open(E.color, "Colore personalizzato");
    if (memcmp(last, E.color, 3)) { memcpy(last, E.color, 3); E.out_valid = 0; }
    y += 50 + 62 + 14;
    if (!E.transparent) {
        float h = ui_para_measure(F(14, 550), "Questa immagine non ha trasparenza: verrà colorato tutto il rettangolo.", L.w - 40, 20) + 28;
        gfx_rrect(L.x, y, L.w, h, 20, col_hex(0xff9500, 0.14f));
        gfx_rrect_border(L.x, y, L.w, h, 20, 1, col_hex(0xff9500, 0.5f));
        ui_para(F(14, 550), "Questa immagine non ha trasparenza: verrà colorato tutto il rettangolo.", L.x + 20, y + 14, L.w - 40, 20, P.text);
        y += h + 14;
    }
    return y;
}

float page_image_tool(float y, PageId which) {
    MediaItem picked;
    if (gallery_take(OWNER_IMAGE, &picked, 1)) editor_load(&picked);
    y = page_header(page_title(which), page_subtitle(which), y);
    if (!E.loaded || E.page != which) {
        return upload_card(y, "Carica un’immagine", which == PG_COLOR ? "PNG o SVG con sfondo trasparente" : "JPG, PNG, WEBP e altre immagini",
                           OWNER_IMAGE, 0, 0);
    }
    char size[32], info[96];
    media_format_size(E.item.bytes, size, sizeof(size));
    snprintf(info, sizeof(info), "%s · %d × %d px", size, E.src.w, E.src.h);
    y = file_bar(y, E.item.name, info, "Cambia immagine", OWNER_IMAGE, 0);
    y = image_stage(y);
    switch (which) {
    case PG_RESIZE: return resize_panel(y);
    case PG_CROP: return crop_panel(y);
    case PG_ROTATE: return rotate_panel(y);
    case PG_FLIP: return flip_panel(y);
    case PG_FILTERS: return filters_panel(y);
    default: return color_panel(y);
    }
}

/* ---------- Converti ---------- */

static const char *const CONVERT_LABELS[5] = {"JPG", "PNG", "WEBP", "PDF", "Base64"};

static void convert_run(void) {
    convert_clear_results();
    for (int i = 0; i < C.count; ++i) {
        ConvResult *r = &C.results[C.nresults++];
        r->copied = -10;
        char base[160];
        media_base_name(C.files[i].name, base, sizeof(base));
        Image img;
        char msg[200];
        if (!media_decode_image(C.files[i].uri, 8192, &img, NULL, NULL, msg, sizeof(msg))) {
            snprintf(r->name, sizeof(r->name), "%s", C.files[i].name);
            r->failed = 1;
            continue;
        }
        int ok = 0;
        if (C.format == 4) {
            const char *n = C.files[i].name;
            const char *dot = strrchr(n, '.');
            int jpeg = dot && (!strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
            r->text = media_data_url(&img, jpeg);
            ok = r->text != NULL;
            if (ok) r->size = (long)strlen(r->text);
            snprintf(r->name, sizeof(r->name), "%s.txt", base);
        } else {
            unsigned char *data = NULL;
            size_t size = 0;
            int fmt = C.format == 0 ? SAVE_JPG : C.format == 1 ? SAVE_PNG : C.format == 2 ? SAVE_WEBP : SAVE_PDF;
            ok = fmt == SAVE_PDF ? platform_encode_pdf(img.px, img.w, img.h, &data, &size)
                                 : platform_encode_image(img.px, img.w, img.h, fmt, 92, &data, &size);
            if (ok) { r->data = data; r->size = (long)size; }
            snprintf(r->name, sizeof(r->name), "%s.%s", base, media_extension(fmt));
        }
        r->failed = !ok;
        img_free(&img);
    }
}

float page_convert(float y) {
    MediaItem picked[48];
    int n = gallery_take(OWNER_CONVERT, picked, 48);
    if (n > 0) {
        convert_free();
        for (int i = 0; i < n; ++i) C.files[i] = picked[i];
        C.count = n;
    }
    y = page_header("Converti immagini", "Scegli i file e il formato di arrivo.", y);
    if (!C.count) return upload_card(y, "Carica una o più immagini", "JPG, PNG, WEBP, GIF, BMP, SVG", OWNER_CONVERT, 0, 1);
    unsigned long long total = 0;
    for (int i = 0; i < C.count; ++i) total += C.files[i].bytes;
    char title[64], size[32];
    if (C.count == 1) snprintf(title, sizeof(title), "%s", C.files[0].name);
    else snprintf(title, sizeof(title), "%d immagini", C.count);
    media_format_size(total, size, sizeof(size));
    y = file_bar(y, title, size, "Cambia file", OWNER_CONVERT, 0);
    /* elenco file */
    int shown = C.count < 6 ? C.count : 6;
    float row = 62, h = shown * row + 12;
    ui_card(L.x, y, L.w, h, 24);
    for (int i = 0; i < shown; ++i) {
        float ry = y + 6 + i * row;
        if (!C.thumbs[i]) {
            unsigned char *rgba = NULL;
            int w, hh;
            if (platform_thumbnail(C.files[i].uri, 128, &rgba, &w, &hh)) {
                C.thumbs[i] = gfx_texture_rgba(rgba, w, hh, 1);
                free(rgba);
            }
        }
        if (C.thumbs[i]) gfx_image(C.thumbs[i], L.x + 14, ry + 8, 46, 46, 0, 0, 1, 1, 10, col_hex(0xffffff, 1));
        else gfx_rrect(L.x + 14, ry + 8, 46, 46, 10, col_alpha(P.text, 0.1f));
        ui_text_fit(F(15, 650), L.x + 72, ry + 12, L.w - 90, C.files[i].name, P.text);
        char s[32];
        media_format_size(C.files[i].bytes, s, sizeof(s));
        font_draw(F(13, 450), L.x + 72, ry + 35, s, -1, P.text2);
    }
    y += h + 4;
    if (C.count > shown) {
        char more[48];
        snprintf(more, sizeof(more), "e altre %d immagini", C.count - shown);
        ui_text_center(F(13, 500), L.x + L.w * 0.5f, y + 4, more, P.text2);
        y += 26;
    }
    y += 10;
    float gy = group_begin("Converti in", y, 42 * 2 + 8);
    int before = C.format;
    ui_chip_grid(CONVERT_LABELS, 5, &C.format, L.x + 20, gy, L.w - 40, 3);
    if (before != C.format) convert_clear_results();
    y += 42 * 2 + 8 + 62 + 14;
    if (C.nresults) {
        float rh = 66;
        float total_h = 46 + 12;
        for (int i = 0; i < C.nresults; ++i) total_h += rh + (C.results[i].text ? 110 : 0);
        ui_card(L.x, y, L.w, total_h, 26);
        label_caps("Risultati", L.x + 20, y + 20, P.text2);
        float ry = y + 46;
        for (int i = 0; i < C.nresults; ++i) {
            ConvResult *r = &C.results[i];
            ui_text_fit(F(15, 650), L.x + 20, ry + 10, L.w - 150, r->name, P.text);
            char s[48];
            if (r->failed) snprintf(s, sizeof(s), "Conversione non riuscita");
            else media_format_size((unsigned long long)r->size, s, sizeof(s));
            font_draw(F(13, 450), L.x + 20, ry + 34, s, -1, r->failed ? col_hex(0xff453a, 1) : P.text2);
            if (!r->failed) {
                const char *label = r->text ? (ui.time - r->copied < 2 ? "Copiato" : "Copia") : "Scarica";
                if (ui_chip(label, 0, L.x + L.w - 120, ry + 10, 100, 40)) {
                    if (r->text) {
                        if (platform_clipboard_set(r->text)) r->copied = ui.time;
                        else ui_toast("Accesso agli appunti negato.");
                    } else {
                        char msg[300];
                        const char *dot = strrchr(r->name, '.');
                        const char *mime = !dot ? "application/octet-stream" : !strcmp(dot, ".jpg") ? "image/jpeg" :
                                           !strcmp(dot, ".png") ? "image/png" : !strcmp(dot, ".webp") ? "image/webp" : "application/pdf";
                        platform_save_download(r->name, mime, r->data, (size_t)r->size, msg, sizeof(msg));
                        ui_toast(msg);
                    }
                }
            }
            ry += rh;
            if (r->text) {
                gfx_rrect(L.x + 20, ry - 6, L.w - 40, 100, 14, P.dark ? col_alpha(P.input, 0.75f) : col_alpha(P.input, 0.9f));
                char preview[260];
                snprintf(preview, sizeof(preview), "%.240s…", r->text);
                ui_push_clip(L.x + 20, ry - 6, L.w - 40, 100);
                text_wrap(F(12.5f, 450), preview, L.x + 32, ry + 4, L.w - 64, 17, P.text2, ALIGN_LEFT, 1);
                ui_pop_clip();
                ry += 110;
            }
        }
        y += total_h + 14;
    }
    return y;
}

/* ---------- Taglia video ---------- */

static void seconds_label(float s, char *out, size_t size) {
    snprintf(out, size, "%.1f s", s);
    for (char *p = out; *p; ++p) if (*p == '.') *p = ',';
}

float page_video(float y) {
    MediaItem picked;
    if (gallery_take(OWNER_VIDEO, &picked, 1)) {
        memset(&V, 0, sizeof(V));
        V.loaded = 1;
        V.item = picked;
        V.duration = picked.duration_ms / 1000.0f;
        if (V.duration <= 0) V.duration = 1;
        V.start = 0;
        V.end = V.duration;
        V.frame_at = -1;
        V.wanted_at = 0;
    }
    y = page_header("Taglia video", "Scegli inizio e fine: il taglio non ricodifica il video.", y);
    if (!V.loaded) return upload_card(y, "Carica un video", "MP4, MOV, WEBM · consigliato fino a 2 GB", OWNER_VIDEO, 1, 0);
    char size[32], info[96], dur[24];
    media_format_size(V.item.bytes, size, sizeof(size));
    seconds_label(V.duration, dur, sizeof(dur));
    snprintf(info, sizeof(info), "%s · %s", size, dur);
    y = file_bar(y, V.item.name, info, "Cambia video", OWNER_VIDEO, 1);
    /* fotogramma all'inizio scelto (aggiornato quando il cursore si ferma) */
    if (fabsf(V.wanted_at - V.frame_at) > 0.05f && (!ui.p.down || ui.capture < 500) && ui.time - V.changed > 0.25) {
        unsigned char *rgba = NULL;
        int w, h;
        if (platform_video_frame(V.item.uri, (long long)(V.wanted_at * 1e6), 720, &rgba, &w, &h)) {
            gfx_texture_free(&V.frame);
            V.frame = gfx_texture_rgba(rgba, w, h, 1);
            V.frame_w = w;
            V.frame_h = h;
            free(rgba);
        }
        V.frame_at = V.wanted_at;
    }
    if (fabsf(V.wanted_at - V.frame_at) > 0.05f) ui.dirty = 1;
    float sh = fminf(L.w * 0.62f, 360);
    ui_card(L.x, y, L.w, sh, 28);
    gfx_rrect(L.x + 12, y + 12, L.w - 24, sh - 24, 18, col_hex(0x000000, 1));
    if (V.frame) {
        float r[4];
        fit_rect(V.frame_w, V.frame_h, L.x + 12, y + 12, L.w - 24, sh - 24, r);
        gfx_image(V.frame, r[0], r[1], r[2], r[3], 0, 0, 1, 1, 0, col_hex(0xffffff, 1));
    }
    char at[24];
    seconds_label(V.frame_at < 0 ? 0 : V.frame_at, at, sizeof(at));
    float bw = font_width(F(12, 700), at, -1) + 16;
    gfx_rrect(L.x + 22, y + sh - 44, bw, 22, 11, col_rgba(0, 0, 0, 0.6f));
    font_draw(F(12, 700), L.x + 30, y + sh - 41, at, -1, col_hex(0xffffff, 1));
    y += sh + 14;

    char v[24];
    float gy = group_begin("Inizio", y, 40);
    seconds_label(V.start, v, sizeof(v));
    ui_text_right(F(15, 700), L.x + L.w - 20, y + 18, v, P.text);
    if (ui_slider(500, &V.start, 0, V.duration, 0.1f, L.x + 22, gy + 4, L.w - 44)) {
        if (V.start > V.end - 0.1f) V.start = fmaxf(0, V.end - 0.1f);
        V.wanted_at = V.start;
        V.changed = ui.time;
    }
    y += 40 + 62 + 14;
    gy = group_begin("Fine", y, 40);
    seconds_label(V.end, v, sizeof(v));
    ui_text_right(F(15, 700), L.x + L.w - 20, y + 18, v, P.text);
    if (ui_slider(501, &V.end, 0, V.duration, 0.1f, L.x + 22, gy + 4, L.w - 44)) {
        if (V.end < V.start + 0.1f) V.end = fminf(V.duration, V.start + 0.1f);
        V.wanted_at = V.end;
        V.changed = ui.time;
    }
    y += 40 + 62 + 14;
    float h = 76;
    ui_card(L.x, y, L.w, h, 24);
    font_draw(F(15, 650), L.x + 20, y + 14, "Durata della clip", -1, P.text2);
    seconds_label(V.end - V.start, v, sizeof(v));
    font_draw(FT(22, 800, -0.02f), L.x + 20, y + 38, v, -1, P.text);
    y += h + 14;
    y += ui_para(F(13.5f, 450), "Il taglio parte dal fotogramma chiave più vicino, quindi può scostarsi di poco.", L.x + 4, y, L.w - 8, 19, P.text2) + 14;
    return y;
}

/* ---------- QR Code ---------- */

static const char *const QR_TYPES[4] = {"URL", "Testo", "Wi-Fi", "Email"};
static const char *const QR_DOTS[6] = {"Quadrati", "Pallini", "Arrotondati", "Extra tondi", "Classy", "Classy tondo"};
static const char *const QR_CORNERS[3] = {"Quadrati", "Cerchi", "Arrotondati"};
static const char *const QR_AUTH[3] = {"WPA/WPA2", "WEP", "Nessuna"};
#define QR_PREVIEW 600

static void qr_payload(char *out, size_t size) {
    if (Q.type == 2) {
        static const char *auth[3] = {"WPA", "WEP", "nopass"};
        char ssid[300], pass[300];
        size_t n = 0;
        for (const char *p = Q.ssid; *p && n + 2 < sizeof(ssid); ++p) {
            if (strchr("\\;,:\"", *p)) ssid[n++] = '\\';
            ssid[n++] = *p;
        }
        ssid[n] = 0;
        n = 0;
        for (const char *p = Q.pass; *p && n + 2 < sizeof(pass); ++p) {
            if (strchr("\\;,:\"", *p)) pass[n++] = '\\';
            pass[n++] = *p;
        }
        pass[n] = 0;
        snprintf(out, size, "WIFI:T:%s;S:%s;P:%s;;", auth[Q.auth], ssid, pass);
    } else if (Q.type == 3) snprintf(out, size, "mailto:%s", Q.data);
    else snprintf(out, size, "%s", Q.data[0] ? Q.data : "https://cronotools.com");
}

static CtQrStyle qr_style(void) {
    CtQrStyle st;
    memset(&st, 0, sizeof(st));
    st.dots = Q.dots;
    st.corners = Q.corners;
    memcpy(st.fg, Q.fg, 3);
    memcpy(st.bg, Q.bg, 3);
    if (Q.logo.px) { st.logo = Q.logo.px; st.logo_w = Q.logo.w; st.logo_h = Q.logo.h; }
    return st;
}

static void qr_update(void) {
    char payload[1400], key[1400];
    qr_payload(payload, sizeof(payload));
    snprintf(key, sizeof(key), "%d%d%d%02x%02x%02x%02x%02x%02x%p|%s", Q.dots, Q.corners, Q.type, Q.fg[0], Q.fg[1], Q.fg[2],
             Q.bg[0], Q.bg[1], Q.bg[2], (void *)Q.logo.px, payload);
    if (!strcmp(key, Q.last_key) && Q.tex) return;
    if (strcmp(key, Q.last_key)) {
        if (!Q.needs) { Q.needs = 1; Q.changed = ui.time; }
        if (ui.time - Q.changed < 0.12 && Q.tex) { ui.dirty = 1; return; }
    }
    snprintf(Q.last_key, sizeof(Q.last_key), "%s", key);
    Q.needs = 0;
    Q.ok = ct_qr_encode(payload, Q.logo.px ? CT_QR_ECC_H : CT_QR_ECC_Q, &Q.qr);
    if (!Q.ok) return;
    if (!Q.pixels) Q.pixels = malloc((size_t)QR_PREVIEW * QR_PREVIEW * 4);
    if (!Q.pixels) return;
    CtQrStyle st = qr_style();
    ct_qr_render(&Q.qr, &st, QR_PREVIEW, Q.pixels);
    if (Q.tex) gfx_texture_update(Q.tex, Q.pixels, QR_PREVIEW, QR_PREVIEW);
    else Q.tex = gfx_texture_rgba(Q.pixels, QR_PREVIEW, QR_PREVIEW, 1);
}

static void qr_init(void) {
    if (Q.init) return;
    Q.init = 1;
    Q.type = 0;
    Q.dots = 2;      /* come il sito: puntini arrotondati */
    Q.corners = 2;   /* angoli extra-rounded */
    Q.fg[0] = Q.fg[1] = Q.fg[2] = 0;
    Q.bg[0] = Q.bg[1] = Q.bg[2] = 255;
}

static void color_button(const char *label, unsigned char *rgb, float x, float y, float w) {
    font_draw(F(13, 600), x, y, label, -1, P.text2);
    float by = y + 22;
    gfx_rrect(x, by, w, 50, 14, P.dark ? col_alpha(P.input, 0.75f) : col_alpha(P.input, 0.9f));
    gfx_rrect_border(x, by, w, 50, 14, 1, P.border);
    gfx_rrect(x + 8, by + 8, 34, 34, 10, col_rgba(rgb[0] / 255.0f, rgb[1] / 255.0f, rgb[2] / 255.0f, 1));
    gfx_rrect_border(x + 8, by + 8, 34, 34, 10, 1, col_alpha(P.text, 0.3f));
    char hex[16];
    snprintf(hex, sizeof(hex), "#%02x%02x%02x", rgb[0], rgb[1], rgb[2]);
    font_draw(F(15, 600), x + 52, by + 15, hex, -1, P.text);
    if (ui_clicked(x, by, w, 50)) color_sheet_open(rgb, label);
}

float page_qr(float y) {
    qr_init();
    MediaItem picked;
    if (gallery_take(OWNER_LOGO, &picked, 1)) {
        Image img;
        char msg[200];
        if (media_decode_image(picked.uri, 512, &img, NULL, NULL, msg, sizeof(msg))) {
            img_free(&Q.logo);
            Q.logo = img;
        } else ui_toast(msg);
    }
    qr_update();
    y = page_header("QR Code", "Scrivi il contenuto: il codice si aggiorna da solo.", y);
    float s = fminf(L.w, 340);
    float px = L.x + (L.w - s) * 0.5f;
    ui_card(px, y, s, s, 30);
    gfx_rrect(px + 14, y + 14, s - 28, s - 28, 20, col_hex((uint32_t)Q.bg[0] << 16 | (uint32_t)Q.bg[1] << 8 | Q.bg[2], 1));
    if (Q.tex && Q.ok) gfx_image(Q.tex, px + 14, y + 14, s - 28, s - 28, 0, 0, 1, 1, 20, col_hex(0xffffff, 1));
    if (!Q.ok) ui_text_center(F(14, 600), px + s * 0.5f, y + s * 0.5f - 10, "Contenuto troppo lungo", col_hex(0xff3b30, 1));
    y += s + 18;

    float inner = Q.type == 2 ? 52 * 3 + 20 : 52;
    float gy = group_begin("Cosa contiene", y, 42 + 14 + inner);
    int before = Q.type;
    ui_chip_grid(QR_TYPES, 4, &Q.type, L.x + 20, gy, L.w - 40, 4);
    if (before != Q.type) { Q.data[0] = 0; ui_unfocus(); }
    gy += 42 + 14;
    if (Q.type == 2) {
        ui_field(601, Q.ssid, sizeof(Q.ssid), "Nome Rete (SSID)", L.x + 20, gy, L.w - 40, 52, 0);
        ui_field(602, Q.pass, sizeof(Q.pass), "Password", L.x + 20, gy + 62, L.w - 40, 52, 0);
        ui_select(603, QR_AUTH, 3, &Q.auth, L.x + 20, gy + 124, L.w - 40, 52);
    } else {
        const char *ph = Q.type == 0 ? "https://tuosito.com" : Q.type == 1 ? "Scrivi testo qui..." : "indirizzo@email.com";
        ui_field(600, Q.data, sizeof(Q.data), ph, L.x + 20, gy, L.w - 40, 52, 0);
    }
    y += 42 + 14 + inner + 62 + 14;

    gy = group_begin("Stile", y, 22 + 52 + 14 + 22 + 52);
    font_draw(F(13, 600), L.x + 20, gy, "Punti", -1, P.text2);
    ui_select(610, QR_DOTS, 6, &Q.dots, L.x + 20, gy + 22, L.w - 40, 52);
    gy += 22 + 52 + 14;
    font_draw(F(13, 600), L.x + 20, gy, "Angoli", -1, P.text2);
    ui_select(611, QR_CORNERS, 3, &Q.corners, L.x + 20, gy + 22, L.w - 40, 52);
    y += 22 + 52 + 14 + 22 + 52 + 62 + 14;

    gy = group_begin("Colori", y, 72);
    float cw = (L.w - 52) / 2;
    color_button("Punti", Q.fg, L.x + 20, gy, cw);
    color_button("Sfondo", Q.bg, L.x + 32 + cw, gy, cw);
    y += 72 + 62 + 14;

    gy = group_begin("Logo al centro (facoltativo)", y, 50);
    if (Q.logo.px) {
        float bw = (L.w - 52) / 2;
        if (ui_button_ghost("Cambia logo", ICON_IMAGE, L.x + 20, gy, bw, 50)) gallery_open(OWNER_LOGO, 0, 0);
        if (ui_button_ghost("Rimuovi", ICON_TRASH, L.x + 32 + bw, gy, bw, 50)) img_free(&Q.logo);
    } else if (ui_button_ghost("Carica immagine", ICON_UPLOAD, L.x + 20, gy, L.w - 40, 50)) gallery_open(OWNER_LOGO, 0, 0);
    y += 50 + 62 + 14;
    return y;
}

static char *qr_svg(void) {
    int n = Q.qr.size;
    float cell = 936.0f / n, origin = (1000 - cell * n) * 0.5f;
    size_t cap = 200000 + (size_t)n * n * 90;
    char *svg = malloc(cap);
    if (!svg) return NULL;
    size_t len = 0;
#define OUT(...) do { int w_ = snprintf(svg + len, cap - len, __VA_ARGS__); if (w_ > 0 && (size_t)w_ < cap - len) len += (size_t)w_; } while (0)
    OUT("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1000 1000\" width=\"1000\" height=\"1000\">");
    OUT("<rect width=\"1000\" height=\"1000\" fill=\"#%02x%02x%02x\"/>", Q.bg[0], Q.bg[1], Q.bg[2]);
    OUT("<g fill=\"#%02x%02x%02x\">", Q.fg[0], Q.fg[1], Q.fg[2]);
    int lx0 = 0, lx1 = -1, ly0 = 0, ly1 = -1;
    if (Q.logo.px) {
        int m = (int)floorf(sqrtf(n * n * 0.1f));
        if (m % 2 == 0) m--;
        lx0 = ly0 = (n - m) / 2;
        lx1 = ly1 = lx0 + m - 1;
    }
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            if (!ct_qr_get(&Q.qr, x, y) || ct_qr_in_finder(&Q.qr, x, y)) continue;
            if (x >= lx0 && x <= lx1 && y >= ly0 && y <= ly1) continue;
            float px = origin + x * cell, py = origin + y * cell;
            if (Q.dots == QR_DOTS_DOTS)
                OUT("<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\"/>", px + cell / 2, py + cell / 2, cell / 2);
            else if (Q.dots == QR_DOTS_SQUARE)
                OUT("<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\"/>", px, py, cell + 0.2f, cell + 0.2f);
            else
                OUT("<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"%.2f\"/>", px, py, cell + 0.2f, cell + 0.2f, cell * 0.35f);
        }
    OUT("</g>");
    const int fx[3] = {0, n - 7, 0}, fy[3] = {0, 0, n - 7};
    for (int i = 0; i < 3; ++i) {
        float ox = origin + fx[i] * cell, oy = origin + fy[i] * cell, c = cell;
        const char *col = "";
        (void)col;
        if (Q.corners == QR_CORNER_DOT) {
            OUT("<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\" fill=\"none\" stroke=\"#%02x%02x%02x\" stroke-width=\"%.2f\"/>",
                ox + 3.5f * c, oy + 3.5f * c, 3 * c, Q.fg[0], Q.fg[1], Q.fg[2], c);
            OUT("<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\" fill=\"#%02x%02x%02x\"/>", ox + 3.5f * c, oy + 3.5f * c, 1.5f * c, Q.fg[0], Q.fg[1], Q.fg[2]);
        } else {
            float rx = Q.corners == QR_CORNER_EXTRA_ROUNDED ? 2.0f * c : 0, rin = Q.corners == QR_CORNER_EXTRA_ROUNDED ? 0.75f * c : 0;
            OUT("<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"%.2f\" fill=\"none\" stroke=\"#%02x%02x%02x\" stroke-width=\"%.2f\"/>",
                ox + 0.5f * c, oy + 0.5f * c, 6 * c, 6 * c, rx * 0.8f, Q.fg[0], Q.fg[1], Q.fg[2], c);
            OUT("<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"%.2f\" fill=\"#%02x%02x%02x\"/>",
                ox + 2 * c, oy + 2 * c, 3 * c, 3 * c, rin, Q.fg[0], Q.fg[1], Q.fg[2]);
        }
    }
    if (Q.logo.px) {
        char *url = media_data_url(&Q.logo, 0);
        if (url) {
            float m = (lx1 - lx0 + 1) * cell;
            float aspect = (float)Q.logo.w / Q.logo.h, w = m - cell, h = w / aspect;
            if (h > m - cell) { h = m - cell; w = h * aspect; }
            if (len + strlen(url) + 300 < cap)
                OUT("<image x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" href=\"%s\"/>", 500 - w / 2, 500 - h / 2, w, h, url);
            free(url);
        }
    }
    OUT("</svg>");
#undef OUT
    return svg;
}

/* ---------- barra azioni fissa ---------- */

void tools_sticky(PageId which) {
    float h = tools_sticky_height(which);
    if (h <= 0) return;
    float x, y, w;
    sticky_frame(&x, &y, &w);
    ui_block(x, y, w, 72);
    ui_glass_strong(x, y, w, 72, 30);
    float bx = x + 10, bw = w - 20, by = y + 10, bh = 52;
    switch (which) {
    case PG_RESIZE: case PG_CROP: case PG_ROTATE: case PG_FLIP: case PG_FILTERS: case PG_COLOR: {
        float half = (bw - 10) * 0.42f;
        if (ui_button_ghost("Reimposta", ICON_NONE, bx, by, half, bh)) {
            ui_unfocus();
            if (which == PG_CROP && (E.src.w != E.item.width || 1)) {
                /* ricarica l'originale per annullare anche le rotazioni */
                MediaItem item = E.item;
                editor_load(&item);
            } else editor_params_reset();
        }
        if (ui_button("Scarica", ICON_DOWNLOAD, bx + half + 10, by, bw - half - 10, bh)) {
            ui_unfocus();
            editor_download();
        }
        break;
    }
    case PG_CONVERT:
        if (ui_button("Converti", ICON_CONVERT, bx, by, bw, bh)) {
            ui_unfocus();
            convert_run();
            int failed = 0;
            for (int i = 0; i < C.nresults; ++i) failed += C.results[i].failed;
            ui_toast(failed ? "Alcune conversioni non sono riuscite." : "Conversione completata: scarica i risultati.");
        }
        break;
    case PG_VIDEO:
        if (ui_button("Taglia e scarica", ICON_VIDEO, bx, by, bw, bh)) {
            char base[160], msg[300];
            media_base_name(V.item.name, base, sizeof(base));
            media_trim_video(V.item.uri, base, V.start, V.end, msg, sizeof(msg));
            ui_toast(msg);
        }
        break;
    case PG_QR: {
        float half = (bw - 10) * 0.36f;
        if (ui_button_ghost("SVG", ICON_CODE, bx, by, half, bh)) {
            ui_unfocus();
            if (Q.ok) {
                char *svg = qr_svg();
                char msg[300];
                if (svg && platform_save_download("qr-cronotools.svg", "image/svg+xml", svg, strlen(svg), msg, sizeof(msg))) ui_toast(msg);
                else ui_toast("Impossibile creare l’SVG.");
                free(svg);
            }
        }
        if (ui_button("Scarica PNG", ICON_DOWNLOAD, bx + half + 10, by, bw - half - 10, bh)) {
            ui_unfocus();
            if (Q.ok) {
                Image out;
                if (img_alloc(&out, 1000, 1000)) {
                    CtQrStyle st = qr_style();
                    ct_qr_render(&Q.qr, &st, 1000, out.px);
                    char msg[300];
                    media_save_image(&out, SAVE_PNG, "qr-cronotools", msg, sizeof(msg));
                    ui_toast(msg);
                    img_free(&out);
                }
            } else ui_toast("Il contenuto è troppo lungo per un QR Code.");
        }
        break;
    }
    default:
        break;
    }
}
