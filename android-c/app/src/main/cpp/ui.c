#include "ui.h"
#include "platform.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Ui ui;
Palette P;
Settings S = {1, 1, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};

/* Colori presi dalle variabili CSS dei temi del sito (css/style.css). */
const ThemeDef themes[THEME_COUNT] = {
    {"light", "Light", 0xf2f2f7, 0xffffff, 0xeef1f6, 0x1c1c1e, 0x3c3c43, 0x006ade, 0.75f},
    {"dark", "Dark", 0x000000, 0x1c1c1e, 0x252527, 0xffffff, 0xebebf5, 0x0a84ff, 0.75f},
    {"gold", "Gold", 0x050503, 0x14120b, 0x262216, 0xf5e6c8, 0xd4c5a3, 0xd4af37, 1.0f},
    {"cyber", "Cyber", 0x050505, 0x0a0a12, 0x1a1a2e, 0xffffff, 0x00f3ff, 0xff0099, 1.0f},
    {"midnight", "Midnight", 0x000000, 0x0f0f12, 0x1f1f26, 0xffffff, 0x94949e, 0x6d6be8, 1.0f},
    {"slate", "Slate", 0x1b262c, 0x26333d, 0x3e505e, 0xdee4e7, 0xaabcc6, 0x64ffda, 1.0f},
    {"forest", "Forest", 0x0d1a12, 0x172e20, 0x295038, 0xe6f5eb, 0x9ccdb0, 0x34c759, 1.0f},
    {"sunset", "Sunset", 0x240e10, 0x3d171b, 0x69282e, 0xffe6e8, 0xffb3ba, 0xff9f0a, 1.0f},
    {"ocean", "Ocean", 0x051923, 0x003554, 0x006494, 0xe6faff, 0x9bd7ea, 0x00a6fb, 1.0f},
    {"latte", "Latte", 0xfdf6e3, 0xfffef8, 0xeee8d5, 0x5c4f3b, 0x7d6e55, 0xcf2d7c, 1.0f},
    {"graphite", "Graphite", 0x121212, 0x1e1e1e, 0x333333, 0xe0e0e0, 0xa0a0a0, 0xffffff, 1.0f},
    {"desert", "Desert", 0x1a140b, 0x2b2114, 0x4a3a24, 0xfff6e5, 0xe7cfa3, 0xe0a84a, 1.0f},
    {"rose", "Rose", 0x141012, 0x1f181c, 0x33272d, 0xf4eaea, 0xd6bfc3, 0xc48a97, 1.0f},
    {"aurora", "Aurora", 0x040d12, 0x071a24, 0x0e2f42, 0xeaffff, 0xb5f3ff, 0x4fd1c5, 1.0f},
    {"solar", "Solar", 0x140800, 0x2a1400, 0x4d2600, 0xfff3e0, 0xffd199, 0xff9800, 1.0f},
    {"cherry", "Cherry", 0x1a0408, 0x3a0a14, 0x5a1422, 0xfff1f4, 0xf2b8c6, 0xe84774, 1.0f},
    {"high-contrast", "High Contrast", 0xffffff, 0xffffff, 0xffffff, 0x000000, 0x000000, 0x0000aa, 1.0f},
};

static float luminance(Color c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

void ui_apply_settings(void) {
    if (S.theme < 0 || S.theme >= THEME_COUNT) S.theme = 1;
    if (S.glass_opacity < 0) S.glass_opacity = 0;
    if (S.glass_opacity > 100) S.glass_opacity = 100;
    const ThemeDef *t = &themes[S.theme];
    P.bg = col_hex(t->bg, 1);
    P.surface = col_hex(t->surface, 1);
    P.input = col_hex(t->input, 1);
    P.text = col_hex(t->text, 1);
    P.text2 = col_hex(t->text2, t->text2_alpha);
    P.accent = col_hex(t->accent, 1);
    P.dark = luminance(P.bg) < 0.45f;
    P.text3 = col_alpha(P.text, 0.4f);
    P.on_accent = luminance(P.accent) > 0.55f ? col_hex(0x000000, 1) : col_hex(0xffffff, 1);
    P.border = P.dark ? col_rgba(1, 1, 1, 0.12f) : col_rgba(0, 0, 0, 0.1f);
    if (S.contrast) {
        P.text2 = col_alpha(P.text, 0.95f);
        P.text3 = col_alpha(P.text, 0.75f);
        P.border = col_alpha(P.text, 0.45f);
    }
    font_set_bold_boost(S.bold);
    gfx_set_saturation(S.monochrome ? 0.0f : S.saturated ? 1.4f : 1.0f);
    ui.animate = !S.motion;
}

static void rgb2hsl(Color c, float out[3]) {
    float mx = fmaxf(c.r, fmaxf(c.g, c.b)), mn = fminf(c.r, fminf(c.g, c.b));
    float h = 0, s = 0, l = (mx + mn) / 2;
    if (mx != mn) {
        float d = mx - mn;
        s = l > 0.5f ? d / (2 - mx - mn) : d / (mx + mn);
        if (mx == c.r) h = (c.g - c.b) / d + (c.g < c.b ? 6 : 0);
        else if (mx == c.g) h = (c.b - c.r) / d + 2;
        else h = (c.r - c.g) / d + 4;
        h /= 6;
    }
    out[0] = h; out[1] = s; out[2] = l;
}

static float hue2rgb(float p, float q, float t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

static void hsl2rgb(float h, float s, float l, float out[3]) {
    h = h - floorf(h);
    if (s == 0) { out[0] = out[1] = out[2] = l; return; }
    float q = l < 0.5f ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    out[0] = hue2rgb(p, q, h + 1.0f / 3);
    out[1] = hue2rgb(p, q, h);
    out[2] = hue2rgb(p, q, h - 1.0f / 3);
}

/* Stessa derivazione di js/cronoblur.js. */
void ui_aurora_theme(AuroraTheme *a) {
    float hsl[3];
    rgb2hsl(P.accent, hsl);
    float sat = fmaxf(0.55f, fminf(0.95f, hsl[1] * 0.9f + 0.1f));
    float lig = P.dark ? 0.45f : 0.74f;
    float hues[4] = {hsl[0], hsl[0] + 0.12f, hsl[0] - 0.1f, hsl[0] + 0.45f};
    for (int i = 0; i < 4; ++i) hsl2rgb(hues[i], sat, lig + (i == 3 ? (P.dark ? 0.05f : -0.04f) : 0), a->orb[i]);
    a->orb_alpha = P.dark ? 0.52f : 0.66f;
    a->base[0] = P.bg.r * 0.9f + a->orb[0][0] * 0.1f;
    a->base[1] = P.bg.g * 0.9f + a->orb[0][1] * 0.1f;
    a->base[2] = P.bg.b * 0.9f + a->orb[0][2] * 0.1f;
    a->dot_alpha = 0.07f;
    a->dot_light = P.dark ? 1.0f : 0.0f;
    if (!GLASS_ON || S.transparency) {
        a->orb_alpha = 0;
        a->base[0] = P.bg.r; a->base[1] = P.bg.g; a->base[2] = P.bg.b;
        a->dot_alpha = 0;
    }
}

/* ---------- input ---------- */

#define MAX_BLOCKS 32
typedef struct { float x, y, w, h; int layer; } Block;
static Block blocks_prev[MAX_BLOCKS], blocks_next[MAX_BLOCKS];
static int nblocks_prev, nblocks_next;
static float ox, oy;
static float off_stack[16][2];
static int off_depth;
typedef struct { float x, y, w, h; } Rect;
static Rect clip_stack[16];
static int clip_depth;
static int pending_tap, pending_release;
static float last_move_y;
static double last_move_time;

void ui_pointer_down(float x, float y, double time) {
    ui.p.down = 1;
    ui.p.pressed = 1;
    ui.p.x = ui.p.sx = x;
    ui.p.y = ui.p.sy = y;
    ui.p.dragging = 0;
    ui.p.vy = 0;
    ui.p.down_time = time;
    ui.p.used = 0;
    last_move_y = y;
    last_move_time = time;
    ui.dirty = 1;
}

void ui_pointer_move(float x, float y, double time) {
    if (!ui.p.down) return;
    ui.p.dx += x - ui.p.x;
    ui.p.dy += y - ui.p.y;
    ui.p.x = x;
    ui.p.y = y;
    if (!ui.p.dragging && hypotf(x - ui.p.sx, y - ui.p.sy) > 10) ui.p.dragging = 1;
    double dt = time - last_move_time;
    if (dt > 0.004) {
        float v = (float)((y - last_move_y) / dt);
        ui.p.vy = ui.p.vy * 0.4f + v * 0.6f;
        last_move_y = y;
        last_move_time = time;
    }
    ui.dirty = 1;
}

void ui_pointer_up(float x, float y, double time) {
    if (!ui.p.down) return;
    ui_pointer_move(x, y, time);
    if (time - last_move_time > 0.08) ui.p.vy = 0;
    ui.p.down = 0;
    pending_release = 1;
    if (!ui.p.dragging) pending_tap = 1;
    ui.dirty = 1;
}

void ui_key(int codepoint) {
    if (ui.key_count < 64) ui.keys[ui.key_count++] = codepoint;
    ui.dirty = 1;
}

void ui_frame_begin(void) {
    ui.p.released = pending_release;
    ui.p.tap = pending_tap;
    pending_release = pending_tap = 0;
    memcpy(blocks_prev, blocks_next, sizeof(Block) * (size_t)nblocks_next);
    nblocks_prev = nblocks_next;
    nblocks_next = 0;
    ox = oy = 0;
    off_depth = 0;
    clip_depth = 0;
    ui.layer = 0;
}

void ui_frame_end(void) {
    ui.p.pressed = 0;
    ui.p.dx = ui.p.dy = 0;
    if (ui.p.released) {
        ui.capture = 0;
        ui.p.released = 0;
    }
    ui.p.tap = 0;
    ui.key_count = 0;
    ui.focus_seen = 0;
    ui.back = 0;
}

void ui_set_layer(int layer) { ui.layer = layer; }

void ui_block(float x, float y, float w, float h) {
    if (nblocks_next < MAX_BLOCKS) blocks_next[nblocks_next++] = (Block){x + ox, y + oy, w, h, ui.layer};
}

void ui_push_offset(float dx, float dy) {
    if (off_depth < 16) {
        off_stack[off_depth][0] = ox;
        off_stack[off_depth][1] = oy;
        off_depth++;
    }
    ox += dx;
    oy += dy;
    gfx_push_offset(dx, dy);
}

void ui_pop_offset(void) {
    if (off_depth > 0) {
        off_depth--;
        ox = off_stack[off_depth][0];
        oy = off_stack[off_depth][1];
    }
    gfx_pop_offset();
}

void ui_push_clip(float x, float y, float w, float h) {
    Rect r = {x + ox, y + oy, w, h};
    if (clip_depth > 0) {
        Rect p = clip_stack[clip_depth - 1];
        float x1 = fminf(r.x + r.w, p.x + p.w), y1 = fminf(r.y + r.h, p.y + p.h);
        r.x = fmaxf(r.x, p.x);
        r.y = fmaxf(r.y, p.y);
        r.w = fmaxf(0, x1 - r.x);
        r.h = fmaxf(0, y1 - r.y);
    }
    if (clip_depth < 16) clip_stack[clip_depth++] = r;
    gfx_push_clip(x, y, w, h);
}

void ui_pop_clip(void) {
    if (clip_depth > 0) clip_depth--;
    gfx_pop_clip();
}

static int point_ok(float px, float py) {
    if (clip_depth > 0) {
        Rect c = clip_stack[clip_depth - 1];
        if (px < c.x || py < c.y || px > c.x + c.w || py > c.y + c.h) return 0;
    }
    for (int i = 0; i < nblocks_prev; ++i) {
        Block *b = &blocks_prev[i];
        if (b->layer > ui.layer && px >= b->x && py >= b->y && px <= b->x + b->w && py <= b->y + b->h) return 0;
    }
    return 1;
}

static int inside(float px, float py, float x, float y, float w, float h) {
    x += ox;
    y += oy;
    return px >= x && py >= y && px <= x + w && py <= y + h;
}

int ui_hover(float x, float y, float w, float h) {
    return inside(ui.p.x, ui.p.y, x, y, w, h) && point_ok(ui.p.x, ui.p.y);
}

int ui_pressing(float x, float y, float w, float h) {
    return ui.p.down && !ui.p.dragging && !ui.capture && inside(ui.p.sx, ui.p.sy, x, y, w, h) &&
           inside(ui.p.x, ui.p.y, x, y, w, h) && point_ok(ui.p.sx, ui.p.sy);
}

int ui_clicked(float x, float y, float w, float h) {
    if (!ui.p.tap || ui.p.used) return 0;
    if (inside(ui.p.sx, ui.p.sy, x, y, w, h) && inside(ui.p.x, ui.p.y, x, y, w, h) && point_ok(ui.p.sx, ui.p.sy)) {
        ui.p.used = 1;
        ui.dirty = 1;
        return 1;
    }
    return 0;
}

/* ---------- scorrimento ---------- */

void ui_scroll_begin(Scroll *s, float x, float y, float w, float h) {
    s->view = h;
    if (ui.p.pressed && inside(ui.p.sx, ui.p.sy, x, y, w, h) && point_ok(ui.p.sx, ui.p.sy)) {
        s->active = 1;
        s->vel = 0;
    }
    if (s->active && ui.p.down && ui.p.dragging && !ui.capture) {
        s->y -= ui.p.dy;
        ui.dirty = 1;
    }
    if (s->active && ui.p.released) {
        s->active = 0;
        if (ui.p.dragging && !ui.capture) s->vel = -ui.p.vy;
    }
    if (!ui.p.down || !s->active) {
        if (fabsf(s->vel) > 5) {
            s->y += s->vel * ui.dt;
            s->vel *= expf(-ui.dt * 3.2f);
            ui.dirty = 1;
        } else s->vel = 0;
    }
    float max = s->content - h;
    if (max < 0) max = 0;
    if (s->y < 0) { s->y = 0; s->vel = 0; }
    if (s->y > max) { s->y = max; s->vel = 0; }
    ui_push_clip(x, y, w, h);
    ui_push_offset(0, -s->y);
}

void ui_scroll_end(Scroll *s, float content_height) {
    ui_pop_offset();
    ui_pop_clip();
    s->content = content_height;
}

void ui_scroll_to(Scroll *s, float y) {
    s->y = y < 0 ? 0 : y;
    s->vel = 0;
}

/* ---------- testo ---------- */

Font F(float size, int weight) { return font_make(size, weight, 0); }
Font FT(float size, int weight, float tracking) { return font_make(size, weight, tracking); }

float ui_text(Font f, float x, float y, const char *text, Color c) { return font_draw(f, x, y, text, -1, c); }

float ui_text_center(Font f, float cx, float y, const char *text, Color c) {
    float w = font_width(f, text, -1);
    return font_draw(f, cx - w * 0.5f, y, text, -1, c);
}

float ui_text_right(Font f, float rx, float y, const char *text, Color c) {
    float w = font_width(f, text, -1);
    return font_draw(f, rx - w, y, text, -1, c);
}

float ui_para(Font f, const char *text, float x, float y, float w, float line, Color c) {
    return text_wrap(f, text, x, y, w, line, c, ALIGN_LEFT, 1);
}

float ui_para_measure(Font f, const char *text, float w, float line) {
    return text_wrap(f, text, 0, 0, w, line, P.text, ALIGN_LEFT, 0);
}

void ui_text_fit(Font f, float x, float y, float w, const char *text, Color c) {
    int len = (int)strlen(text);
    if (font_width(f, text, len) <= w) {
        font_draw(f, x, y, text, len, c);
        return;
    }
    float ell = font_width(f, "…", -1);
    int cut = len;
    while (cut > 0 && font_width(f, text, cut) + ell > w) cut = utf8_prev(text, cut);
    float end = font_draw(f, x, y, text, cut, c);
    font_draw(f, end, y, "…", -1, c);
}

/* ---------- superfici ---------- */

Color ui_tint(Color c, float alpha) { return col_alpha(c, alpha); }

static void glass_impl(float x, float y, float w, float h, float r, float extra) {
    if (!GLASS_ON || S.transparency) {
        Color fill = S.transparency ? P.surface : col_alpha(P.surface, 1);
        if (GLASS_ON || P.dark) gfx_shadow(x, y + 4, w, h, r, 12, col_rgba(0, 0, 0, P.dark ? 0.3f : 0.08f));
        else gfx_shadow(x, y + 2, w, h, r, 10, col_rgba(0, 0, 0, 0.06f));
        gfx_rrect(x, y, w, h, r, fill);
        gfx_rrect_border(x, y, w, h, r, 1, (S.borders || S.contrast) ? col_alpha(P.text, 0.5f) : P.border);
        return;
    }
    float a = 0.18f + S.glass_opacity / 100.0f * 0.6f + extra;
    if (a > 0.97f) a = 0.97f;
    gfx_shadow(x, y + 10, w, h, r, 22, col_rgba(0, 0, 0, P.dark ? 0.28f : 0.10f));
    gfx_rrect(x, y, w, h, r, col_alpha(P.surface, a));
    float hh = h * 0.42f;
    gfx_rrect_vgrad(x, y, w, hh < 2 * r ? fminf(h, 2 * r) : hh, r, col_rgba(1, 1, 1, P.dark ? 0.16f : 0.5f),
                    col_rgba(1, 1, 1, 0));
    Color rim_top = col_rgba(1, 1, 1, P.dark ? 0.22f : 0.85f), rim_bottom = col_rgba(1, 1, 1, P.dark ? 0.08f : 0.4f);
    if (S.borders || S.contrast) rim_top = rim_bottom = col_alpha(P.text, 0.5f);
    gfx_rrect_border_vgrad(x, y, w, h, r, 1, rim_top, rim_bottom);
}

void ui_glass(float x, float y, float w, float h, float r) { glass_impl(x, y, w, h, r, 0); }
void ui_glass_level(float x, float y, float w, float h, float r, float extra) { glass_impl(x, y, w, h, r, extra); }
void ui_glass_strong(float x, float y, float w, float h, float r) { glass_impl(x, y, w, h, r, 0.32f); }
void ui_card(float x, float y, float w, float h, float r) { glass_impl(x, y, w, h, r, 0.08f); }

void ui_icon_tile(IconId icon, Color bg, float x, float y, float size, float radius) {
    gfx_rrect(x, y, size, size, radius, bg);
    gfx_rrect_vgrad(x, y, size, size * 0.5f, radius, col_rgba(1, 1, 1, 0.22f), col_rgba(1, 1, 1, 0));
    float is = size * 0.55f;
    icon_draw(icon, x + (size - is) * 0.5f, y + (size - is) * 0.5f, is, 2.0f, col_hex(0xffffff, 1));
}

void ui_badge_text(const char *text, Color bg, float x, float y, float size, float radius) {
    gfx_rrect(x, y, size, size, radius, bg);
    gfx_rrect_vgrad(x, y, size, size * 0.5f, radius, col_rgba(1, 1, 1, 0.22f), col_rgba(1, 1, 1, 0));
    float fs = strlen(text) > 2 ? size * 0.3f : size * 0.42f;
    Font f = F(fs, 800);
    ui_text_center(f, x + size * 0.5f, y + (size - font_line_height(f)) * 0.5f, text, col_hex(0xffffff, 1));
}

/* ---------- controlli ---------- */

static void label_with_icon(const char *label, IconId icon, float x, float y, float w, float h, Font f, Color c) {
    float tw = font_width(f, label, -1), iw = (int)icon >= 0 ? 18 + 8 : 0;
    float sx = x + (w - tw - iw) * 0.5f, ty = y + (h - font_line_height(f)) * 0.5f;
    if ((int)icon >= 0) icon_draw(icon, sx, y + (h - 18) * 0.5f, 18, 2.2f, c);
    font_draw(f, sx + iw, ty, label, -1, c);
}

int ui_button(const char *label, IconId icon, float x, float y, float w, float h) {
    int press = ui_pressing(x, y, w, h);
    float r = h * 0.5f;
    Color base = press ? col_mix(P.accent, col_hex(0x000000, 1), 0.15f) : P.accent;
    gfx_shadow(x, y + 6, w, h, r, 14, col_alpha(P.accent, 0.35f));
    gfx_rrect(x, y, w, h, r, base);
    if (GLASS_ON && !S.transparency) {
        gfx_rrect_vgrad(x, y, w, h * 0.48f, r, col_rgba(1, 1, 1, 0.38f), col_rgba(1, 1, 1, 0));
        gfx_rrect_vgrad(x, y + h * 0.5f, w, h * 0.5f, r, col_rgba(1, 1, 1, 0), col_rgba(1, 1, 1, 0.14f));
        gfx_rrect_border(x, y, w, h, r, 1, col_rgba(1, 1, 1, 0.25f));
    }
    if (S.borders) gfx_rrect_border(x, y, w, h, r, 1.5f, col_alpha(P.text, 0.6f));
    label_with_icon(label, icon, x, y, w, h, F(16, 700), P.on_accent);
    return ui_clicked(x, y, w, h);
}

int ui_button_ghost(const char *label, IconId icon, float x, float y, float w, float h) {
    int press = ui_pressing(x, y, w, h);
    ui_glass(x, y, w, h, h * 0.5f);
    if (press) gfx_rrect(x, y, w, h, h * 0.5f, col_alpha(P.text, 0.08f));
    label_with_icon(label, icon, x, y, w, h, F(16, 650), P.text);
    return ui_clicked(x, y, w, h);
}

int ui_link(const char *label, float x, float y, Color c) {
    Font f = F(15, 650);
    float w = font_width(f, label, -1), h = font_line_height(f);
    int press = ui_pressing(x - 6, y - 8, w + 12, h + 16);
    font_draw(f, x, y, label, -1, press ? col_alpha(c, 0.6f) : c);
    return ui_clicked(x - 6, y - 8, w + 12, h + 16);
}

int ui_chip(const char *label, int selected, float x, float y, float w, float h) {
    int press = ui_pressing(x, y, w, h);
    float r = fminf(h * 0.5f, 14);
    if (selected) {
        gfx_rrect(x, y, w, h, r, P.accent);
        if (GLASS_ON && !S.transparency) gfx_rrect_vgrad(x, y, w, h * 0.5f, r, col_rgba(1, 1, 1, 0.3f), col_rgba(1, 1, 1, 0));
    } else {
        gfx_rrect(x, y, w, h, r, P.dark ? col_rgba(1, 1, 1, 0.08f) : col_rgba(0, 0, 0, 0.05f));
        gfx_rrect_border(x, y, w, h, r, 1, (S.borders || S.contrast) ? col_alpha(P.text, 0.45f) : P.border);
    }
    if (press) gfx_rrect(x, y, w, h, r, col_alpha(P.text, 0.08f));
    Font f = F(14, selected ? 700 : 600);
    float maxw = w - 12;
    float tw = font_width(f, label, -1);
    if (tw > maxw) { f = F(12, selected ? 700 : 600); tw = font_width(f, label, -1); }
    font_draw(f, x + (w - fminf(tw, maxw)) * 0.5f, y + (h - font_line_height(f)) * 0.5f, label, -1,
              selected ? P.on_accent : P.text);
    return ui_clicked(x, y, w, h);
}

int ui_icon_button(IconId icon, float x, float y, float size) {
    int press = ui_pressing(x, y, size, size);
    if (press) gfx_circle(x + size * 0.5f, y + size * 0.5f, size * 0.5f, col_alpha(P.text, 0.1f));
    float is = size * 0.5f;
    icon_draw(icon, x + (size - is) * 0.5f, y + (size - is) * 0.5f, is, 2.2f, P.text);
    return ui_clicked(x, y, size, size);
}

int ui_toggle(int *value, float x, float y) {
    const float w = 51, h = 31;
    int changed = 0;
    if (ui_clicked(x - 6, y - 6, w + 12, h + 12)) { *value = !*value; changed = 1; }
    Color track = *value ? col_hex(0x34c759, 1) : (P.dark ? col_rgba(0.47f, 0.47f, 0.5f, 0.36f) : col_rgba(0.47f, 0.47f, 0.5f, 0.2f));
    gfx_rrect(x, y, w, h, h * 0.5f, track);
    if (S.borders) gfx_rrect_border(x, y, w, h, h * 0.5f, 1.5f, col_alpha(P.text, 0.5f));
    float kx = *value ? x + w - h + 2 : x + 2;
    gfx_shadow(kx, y + 3, h - 4, h - 4, (h - 4) * 0.5f, 4, col_rgba(0, 0, 0, 0.25f));
    gfx_circle(kx + (h - 4) * 0.5f, y + h * 0.5f, (h - 4) * 0.5f, col_hex(0xffffff, 1));
    return changed;
}

int ui_slider(int id, float *value, float min, float max, float step, float x, float y, float w) {
    const float h = 28;
    int changed = 0;
    if (ui.p.pressed && inside(ui.p.sx, ui.p.sy, x - 4, y - 8, w + 8, h + 16) && point_ok(ui.p.sx, ui.p.sy)) ui.capture = id;
    if (ui.capture == id && ui.p.down) {
        float t = (ui.p.x - (x + ox)) / w;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float v = min + t * (max - min);
        if (step > 0) v = roundf(v / step) * step;
        if (v < min) v = min;
        if (v > max) v = max;
        if (v != *value) { *value = v; changed = 1; }
        ui.dirty = 1;
    }
    float t = (*value - min) / (max - min);
    float cy = y + h * 0.5f;
    gfx_rrect(x, cy - 2, w, 4, 2, P.dark ? col_rgba(1, 1, 1, 0.16f) : col_rgba(0, 0, 0, 0.1f));
    gfx_rrect(x, cy - 2, w * t, 4, 2, P.accent);
    float kx = x + w * t;
    gfx_shadow(kx - 13, cy - 11, 26, 26, 13, 5, col_rgba(0, 0, 0, 0.25f));
    gfx_circle(kx, cy, 13, col_hex(0xffffff, 1));
    if (S.borders) gfx_ring(kx, cy, 13, 1.5f, col_alpha(P.text, 0.5f));
    return changed;
}

int ui_row_button(float x, float y, float w, float h) {
    if (ui_pressing(x, y, w, h)) gfx_rrect(x, y, w, h, 14, col_alpha(P.text, 0.07f));
    return ui_clicked(x, y, w, h);
}

/* ---------- campi di testo ---------- */

static int field_hit_id;

int ui_next_field_kind;
static char field_known[16384];   /* testo del campo attivo già allineato con la tastiera */

void ui_unfocus(void) {
    if (ui.focus) platform_keyboard_close();
    ui.focus = 0;
}

/* Taglia a cap byte senza spezzare un carattere UTF-8. */
static void copy_utf8(char *dst, int cap, const char *src) {
    int n = (int)strlen(src);
    if (n >= cap) {
        n = cap - 1;
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) --n;
    }
    memcpy(dst, src, (size_t)n);
    dst[n] = '\0';
}

static void append_utf8(char *buf, int cap, int cp) {
    int len = (int)strlen(buf);
    char tmp[4];
    int n;
    if (cp < 0x80) { tmp[0] = (char)cp; n = 1; }
    else if (cp < 0x800) { tmp[0] = (char)(0xC0 | (cp >> 6)); tmp[1] = (char)(0x80 | (cp & 0x3F)); n = 2; }
    else if (cp < 0x10000) { tmp[0] = (char)(0xE0 | (cp >> 12)); tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); tmp[2] = (char)(0x80 | (cp & 0x3F)); n = 3; }
    else { tmp[0] = (char)(0xF0 | (cp >> 18)); tmp[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); tmp[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); tmp[3] = (char)(0x80 | (cp & 0x3F)); n = 4; }
    if (len + n >= cap) return;
    memcpy(buf + len, tmp, (size_t)n);
    buf[len + n] = '\0';
}

int ui_field(int id, char *buf, int cap, const char *placeholder, float x, float y, float w, float h, int multiline) {
    int changed = 0;
    int kind = multiline ? 1 : ui_next_field_kind;
    ui_next_field_kind = 0;
    if (ui_clicked(x, y, w, h)) {
        ui.focus = id;
        field_hit_id = id;
        copy_utf8(field_known, (int)sizeof(field_known), buf);
        platform_keyboard_open(buf, kind);
        ui.focus_reveal = 1;
        ui.reveal_since = -1;
    }
    int focused = ui.focus == id;
    if (focused) {
        field_hit_id = id;
        ui.focus_y = y + oy;
        ui.focus_h = h;
        ui.focus_seen = 1;
        /* testo scritto con la tastiera (accenti, simboli, suggerimenti compresi) */
        static char typed[16384];
        if (strcmp(buf, field_known) != 0) {
            /* l'app ha cambiato il testo da sola: lo passa al campo Android */
            copy_utf8(field_known, (int)sizeof(field_known), buf);
            platform_keyboard_set(buf);
        } else if (platform_keyboard_poll(typed, (int)sizeof(typed))) {
            if (!multiline) for (char *c = typed; *c; ++c) if (*c == '\n') *c = ' ';
            if (strcmp(typed, buf) != 0) {
                copy_utf8(buf, cap, typed);
                changed = 1;
            }
            copy_utf8(field_known, (int)sizeof(field_known), buf);
        }
        for (int i = 0; i < ui.key_count; ++i) {
            int k = ui.keys[i];
            if (k == KEY_BACKSPACE) {
                int len = (int)strlen(buf);
                if (len > 0) { buf[utf8_prev(buf, len)] = '\0'; changed = 1; }
            } else if (k == KEY_ENTER) {
                if (multiline) { append_utf8(buf, cap, '\n'); changed = 1; }
                else ui_unfocus();
            } else if (k >= 32 || k == '\t') {
                append_utf8(buf, cap, k);
                changed = 1;
            }
        }
        if (ui.key_count && ui.focus == id && strcmp(buf, field_known) != 0) {
            /* tasti fisici: anche il campo Android deve vederli */
            copy_utf8(field_known, (int)sizeof(field_known), buf);
            platform_keyboard_set(buf);
        }
    }
    float r = multiline ? 18 : fminf(h * 0.5f, 16);
    gfx_rrect(x, y, w, h, r, P.dark ? col_alpha(P.input, 0.75f) : col_alpha(P.input, 0.9f));
    gfx_rrect_border(x, y, w, h, r, focused ? 2 : 1, focused ? P.accent : ((S.borders || S.contrast) ? col_alpha(P.text, 0.45f) : P.border));
    Font f = multiline ? FT(15, 450, 0) : F(16, 450);
    float pad = 14, line = multiline ? 21 : font_line_height(f);
    ui_push_clip(x + 2, y + 2, w - 4, h - 4);
    if (!buf[0] && !focused) {
        if (multiline) ui_para(f, placeholder, x + pad, y + 12, w - pad * 2, line, P.text3);
        else ui_text_fit(f, x + pad, y + (h - line) * 0.5f, w - pad * 2, placeholder, P.text3);
    } else if (multiline) {
        float th = text_wrap(f, buf, 0, 0, w - pad * 2, line, P.text, ALIGN_LEFT, 0);
        float shift = th + 12 > h - 12 && focused ? th + 24 - h : 0;
        text_wrap(f, buf, x + pad, y + 12 - shift, w - pad * 2, line, P.text, ALIGN_LEFT, 1);
        if (focused && fmodf(ui.time, 1.0f) < 0.55f) {
            /* cursore alla fine dell'ultima riga */
            const char *last = strrchr(buf, '\n');
            const char *tail = last ? last + 1 : buf;
            float lw = font_width(f, tail, -1);
            float tw = w - pad * 2;
            while (lw > tw) lw -= tw;
            float cy = y + 12 - shift + (th > 0 ? th - line : 0);
            if (buf[0] && buf[strlen(buf) - 1] == '\n') { lw = 0; cy += line; }
            gfx_rect(x + pad + lw + 1, cy + 2, 2, line - 4, P.accent);
            ui.dirty = 1;
        }
    } else {
        float tw = font_width(f, buf, -1), avail = w - pad * 2 - 4;
        float sx = tw > avail ? x + pad - (tw - avail) : x + pad;
        float end = font_draw(f, sx, y + (h - line) * 0.5f, buf, -1, P.text);
        if (focused && fmodf(ui.time, 1.0f) < 0.55f) {
            gfx_rect(end + 1, y + (h - line) * 0.5f + 2, 2, line - 4, P.accent);
        }
        if (focused) ui.dirty = 1;
    }
    ui_pop_clip();
    return changed;
}

/* ---------- menu a tendina ---------- */

static struct {
    int open, id;
    const char *const *options;
    int count;
    int *value;
    float t;
    Scroll scroll;
} picker;

int ui_select(int id, const char *const *options, int count, int *value, float x, float y, float w, float h) {
    int press = ui_pressing(x, y, w, h);
    gfx_rrect(x, y, w, h, fminf(h * 0.5f, 16), P.dark ? col_alpha(P.input, 0.75f) : col_alpha(P.input, 0.9f));
    gfx_rrect_border(x, y, w, h, fminf(h * 0.5f, 16), 1, (S.borders || S.contrast) ? col_alpha(P.text, 0.45f) : P.border);
    if (press) gfx_rrect(x, y, w, h, fminf(h * 0.5f, 16), col_alpha(P.text, 0.06f));
    Font f = F(16, 550);
    int v = *value >= 0 && *value < count ? *value : 0;
    ui_text_fit(f, x + 14, y + (h - font_line_height(f)) * 0.5f, w - 50, options[v], P.text);
    gfx_push_offset(0, 0);
    float cx = x + w - 28, cy = y + h * 0.5f;
    gfx_line(cx, cy - 3, cx + 5, cy + 2, 2, P.text2);
    gfx_line(cx + 5, cy + 2, cx + 10, cy - 3, 2, P.text2);
    gfx_pop_offset();
    if (ui_clicked(x, y, w, h)) {
        ui_unfocus();
        picker.open = 1;
        picker.id = id;
        picker.options = options;
        picker.count = count;
        picker.value = value;
        picker.t = 0;
        picker.scroll.y = 0;
        picker.scroll.vel = 0;
    }
    return 0;
}

float ui_chip_grid(const char *const *labels, int count, int *value, float x, float y, float w, int cols) {
    const float gap = 8, h = 42;
    if (cols < 1) cols = 1;
    float cw = (w - gap * (cols - 1)) / cols;
    int rows = (count + cols - 1) / cols;
    for (int i = 0; i < count; ++i) {
        int r = i / cols, c = i % cols;
        if (ui_chip(labels[i], *value == i, x + c * (cw + gap), y + r * (h + gap), cw, h)) *value = i;
    }
    return rows * h + (rows - 1) * gap;
}

/* ---------- avvisi ---------- */

static char toast_text[256];
static float toast_time = -100;

void ui_toast(const char *message) {
    snprintf(toast_text, sizeof(toast_text), "%s", message);
    toast_time = ui.time;
    ui.dirty = 1;
}

int ui_overlay_open(void) { return picker.open; }

void ui_overlays(void) {
    ui_set_layer(50);
    if (picker.open) {
        if (ui.back) { picker.open = 0; ui.back = 0; }
        picker.t = fminf(1, picker.t + ui.dt * (ui.animate ? 5 : 100));
        float e = ease_out(picker.t);
        gfx_rect(0, 0, ui.w, ui.h, col_rgba(0, 0, 0, 0.45f * e));
        float row = 52, pad = 12;
        float list_h = fminf(picker.count * row + pad * 2, ui.h * 0.6f);
        float sheet_w = fminf(ui.w - 24, 520);
        float sx = (ui.w - sheet_w) * 0.5f;
        float sy = ui.h - ui.inset[2] - 12 - list_h + (1 - e) * (list_h + 40);
        ui_block(0, 0, ui.w, ui.h);
        ui_glass_level(sx, sy, sheet_w, list_h, 26, 0.7f);
        ui_scroll_begin(&picker.scroll, sx, sy + pad, sheet_w, list_h - pad * 2);
        for (int i = 0; i < picker.count; ++i) {
            float ry = sy + pad + i * row;
            int sel = *picker.value == i;
            if (ui_row_button(sx + 8, ry, sheet_w - 16, row)) {
                *picker.value = i;
                picker.open = 0;
            }
            if (sel) gfx_rrect(sx + 8, ry + 2, sheet_w - 16, row - 4, 14, col_alpha(P.accent, 0.18f));
            Font f = F(16, sel ? 700 : 500);
            ui_text_fit(f, sx + 24, ry + (row - font_line_height(f)) * 0.5f, sheet_w - 80, picker.options[i], sel ? P.accent : P.text);
            if (sel) icon_draw(ICON_CHECK, sx + sheet_w - 46, ry + (row - 20) * 0.5f, 20, 2.4f, P.accent);
        }
        ui_scroll_end(&picker.scroll, picker.count * row);
        if (picker.open && ui_clicked(0, 0, ui.w, sy)) picker.open = 0;
        if (picker.t < 1) ui.dirty = 1;
    }
    float age = ui.time - toast_time;
    if (age < 2.8f && toast_text[0]) {
        float a = age < 0.2f ? age / 0.2f : age > 2.4f ? (2.8f - age) / 0.4f : 1;
        gfx_set_opacity(a);
        Font f = F(14, 600);
        float maxw = fminf(ui.w - 48, 420);
        float th = text_wrap(f, toast_text, 0, 0, maxw - 32, 19, P.text, ALIGN_CENTER, 0);
        float h = th + 24, w = fminf(maxw, font_width(f, toast_text, -1) + 36);
        if (w < 120) w = 120;
        float x = (ui.w - w) * 0.5f, y = ui.h - ui.inset[2] - ui.ime - 96 - h;
        ui_glass_level(x, y, w, h, fminf(h * 0.5f, 22), 0.6f);
        text_wrap(f, toast_text, x + 16, y + 12, w - 32, 19, P.text, ALIGN_CENTER, 1);
        gfx_set_opacity(1);
        ui.dirty = 1;
    }
}

/* ---------- animazioni ---------- */

float ease_out(float t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

float ui_spring(float *value, float *velocity, float target, float stiffness, float damping) {
    if (!ui.animate) {
        *value = target;
        *velocity = 0;
        return *value;
    }
    float dt = fminf(ui.dt, 1.0f / 30);
    int steps = 4;
    for (int i = 0; i < steps; ++i) {
        float h = dt / steps;
        float force = (target - *value) * stiffness - *velocity * damping;
        *velocity += force * h;
        *value += *velocity * h;
    }
    if (fabsf(*value - target) < 0.001f && fabsf(*velocity) < 0.01f) {
        *value = target;
        *velocity = 0;
    } else ui.dirty = 1;
    return *value;
}

float ui_approach(float *value, float target, float speed) {
    if (!ui.animate) { *value = target; return target; }
    float k = 1 - expf(-speed * ui.dt);
    *value += (target - *value) * k;
    if (fabsf(*value - target) < 0.002f) *value = target;
    else ui.dirty = 1;
    return *value;
}
