#include "icons.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Oltre ai comandi SVG il parser accetta due scorciatoie:
 *   O cx cy r          cerchio
 *   R x y w h r        rettangolo arrotondato */
static const char *const icon_paths[ICON_COUNT] = {
    [ICON_MENU] = "M3 12h18M3 6h18M3 18h18",
    [ICON_GEAR] = "O12 12 3M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z",
    [ICON_CLOSE] = "M18 6L6 18M6 6l12 12",
    [ICON_CONVERT] = "M17 3l4 4-4 4M3 7h18M7 21l-4-4 4-4M21 17H3",
    [ICON_RESIZE] = "M15 3h6v6M9 21H3v-6M21 3l-7 7M3 21l7-7",
    [ICON_CROP] = "M6.13 1L6 16a2 2 0 0 0 2 2h15M1 6.13L16 6a2 2 0 0 1 2 2v15",
    [ICON_ROTATE] = "M2.5 2v6h6M2.66 15.57a10 10 0 1 0 .57-8.38",
    [ICON_FLIP] = "M16 3h5v5M4 20L21 3M21 16v5h-5",
    [ICON_FILTERS] = "M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z",
    [ICON_COLOR] = "O12 12 10M12 2a4 4 0 0 1 4 4c0 2-2 3-2 5",
    [ICON_VIDEO] = "M23 7l-7 5 7 5zR1 5 15 14 2",
    [ICON_QR] = "M3 3h7v7H3zM14 3h7v7h-7zM14 14h7v7h-7zM3 14h7v7H3z",
    [ICON_CODE] = "M16 18l6-6-6-6M8 6l-6 6 6 6",
    [ICON_LOCK] = "R4 11 16 10 2M8 11V7a4 4 0 0 1 8 0v4",
    [ICON_GIFT] = "M20 12v9H4v-9M2 7h20v5H2zM12 22V7M12 7H7.5a2.5 2.5 0 1 1 0-5C11 2 12 7 12 7zM12 7h4.5a2.5 2.5 0 1 0 0-5C13 2 12 7 12 7z",
    [ICON_USER] = "O12 8 4M4 21a8 8 0 0 1 16 0",
    [ICON_STAR] = "M12 3l2.6 5.6 6 .7-4.5 4.1 1.2 6L12 16.4 6.7 19.4l1.2-6L3.4 9.3l6-.7z",
    [ICON_INFO] = "O12 12 9M12 16v-5M12 8h.01",
    [ICON_FILE] = "M14 3H6v18h12V7zM14 3v4h4M9 13h6M9 17h6",
    [ICON_BAG] = "M5 8h14l-1 13H6zM9 8V6a3 3 0 0 1 6 0v2",
    [ICON_GRID] = "R3 3 7 7 1.5R14 3 7 7 1.5R3 14 7 7 1.5R14 14 7 7 1.5",
    [ICON_UPLOAD] = "M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4M17 8l-5-5-5 5M12 3v12",
    [ICON_CHEVRON] = "M9 6l6 6-6 6",
    [ICON_ARROW_RIGHT] = "M5 12h14M13 6l6 6-6 6",
    [ICON_ARROW_LEFT] = "M19 12H5M11 6l-6 6 6 6",
    [ICON_SEARCH] = "O11 11 7M20 20l-3.7-3.7",
    [ICON_PLUS] = "M12 5v14M5 12h14",
    [ICON_MINUS] = "M5 12h14",
    [ICON_CHECK] = "M20 6L9 17l-5-5",
    [ICON_DOWNLOAD] = "M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4M7 10l5 5 5-5M12 15V3",
    [ICON_COPY] = "R9 9 13 13 2M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1",
    [ICON_HOME] = "M3 10.5L12 3l9 7.5V20a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z",
    [ICON_TOOLBOX] = "R3 7 18 13 2M8 7V5a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2M3 13h18",
    [ICON_SPROUT] = "M12 21v-8M12 13c0-4-3-6-7-6 0 4 3 6 7 6zM12 11c0-4 3-7 8-7 0 5-3 7-8 7z",
    [ICON_HELP] = "O12 12 9M9.1 9a3 3 0 0 1 5.8 1c0 2-3 2.5-3 4M12 17h.01",
    [ICON_ROTATE_RIGHT] = "M21.5 2v6h-6M21.34 15.57a10 10 0 1 1-.57-8.38",
    [ICON_PLAY] = "M7 4l13 8-13 8z",
    [ICON_PASTE] = "R8 2 8 4 1M16 4h2a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h2",
    [ICON_TEXT] = "M4 7V4h16v3M9 20h6M12 4v16",
    [ICON_IMAGE] = "R3 3 18 18 2O8.5 8.5 1.5M21 15l-5-5L5 21",
    [ICON_LINK] = "M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71",
    [ICON_SHARE] = "O18 5 3O6 12 3O18 19 3M8.59 13.51l6.83 3.98M15.41 6.51l-6.82 3.98",
    [ICON_TRASH] = "M3 6h18M8 6V4h8v2M19 6l-1 14H6L5 6",
};

#define MAX_POINTS 1024
typedef struct { float x, y; int move; } Pt;
static Pt pts[MAX_POINTS];
static int npts;

static void add(float x, float y, int move) {
    if (npts < MAX_POINTS) pts[npts++] = (Pt){x, y, move};
}

static const char *skip(const char *p) {
    while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
    return p;
}

static int number(const char **pp, float *out) {
    const char *p = skip(*pp);
    char *end;
    if (!*p || !(isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.')) return 0;
    *out = strtof(p, &end);
    if (end == p) return 0;
    *pp = end;
    return 1;
}

static int flag(const char **pp, float *out) {
    const char *p = skip(*pp);
    if (*p == '0' || *p == '1') {
        *out = (float)(*p - '0');
        *pp = p + 1;
        return 1;
    }
    return 0;
}

static void arc_to(float x0, float y0, float rx, float ry, float rot, int large, int sweep, float x1, float y1) {
    if (rx == 0 || ry == 0) { add(x1, y1, 0); return; }
    rx = fabsf(rx); ry = fabsf(ry);
    float phi = rot * (float)M_PI / 180.0f, cp = cosf(phi), sp = sinf(phi);
    float dx = (x0 - x1) * 0.5f, dy = (y0 - y1) * 0.5f;
    float x1p = cp * dx + sp * dy, y1p = -sp * dx + cp * dy;
    float lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1) { float s = sqrtf(lambda); rx *= s; ry *= s; }
    float num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
    float den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
    float coef = den > 0 ? sqrtf(fmaxf(0, num / den)) : 0;
    if (large == sweep) coef = -coef;
    float cxp = coef * rx * y1p / ry, cyp = -coef * ry * x1p / rx;
    float cx = cp * cxp - sp * cyp + (x0 + x1) * 0.5f, cy = sp * cxp + cp * cyp + (y0 + y1) * 0.5f;
    float ux = (x1p - cxp) / rx, uy = (y1p - cyp) / ry, vx = (-x1p - cxp) / rx, vy = (-y1p - cyp) / ry;
    float start = atan2f(uy, ux);
    float delta = atan2f(ux * vy - uy * vx, ux * vx + uy * vy);
    if (!sweep && delta > 0) delta -= 2 * (float)M_PI;
    else if (sweep && delta < 0) delta += 2 * (float)M_PI;
    int steps = (int)ceilf(fabsf(delta) / ((float)M_PI / 16) * fmaxf(1.0f, fmaxf(rx, ry) / 8.0f));
    if (steps < 4) steps = 4;
    if (steps > 96) steps = 96;
    for (int i = 1; i <= steps; ++i) {
        float a = start + delta * i / steps;
        float ex = rx * cosf(a), ey = ry * sinf(a);
        add(cp * ex - sp * ey + cx, sp * ex + cp * ey + cy, 0);
    }
}

static void cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
    for (int i = 1; i <= 16; ++i) {
        float t = i / 16.0f, u = 1 - t;
        add(u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3,
            u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3, 0);
    }
}

static void circle(float cx, float cy, float r) {
    int steps = 40;
    for (int i = 0; i <= steps; ++i) {
        float a = 2 * (float)M_PI * i / steps;
        add(cx + r * cosf(a), cy + r * sinf(a), i == 0);
    }
}

static void round_rect(float x, float y, float w, float h, float r) {
    add(x + r, y, 1);
    add(x + w - r, y, 0);
    arc_to(x + w - r, y, r, r, 0, 0, 1, x + w, y + r);
    add(x + w, y + h - r, 0);
    arc_to(x + w, y + h - r, r, r, 0, 0, 1, x + w - r, y + h);
    add(x + r, y + h, 0);
    arc_to(x + r, y + h, r, r, 0, 0, 1, x, y + h - r);
    add(x, y + r, 0);
    arc_to(x, y + r, r, r, 0, 0, 1, x + r, y);
}

static void parse(const char *d) {
    npts = 0;
    float cx = 0, cy = 0, sx = 0, sy = 0, lcx = 0, lcy = 0;
    char cmd = 0, last = 0;
    const char *p = d;
    for (;;) {
        p = skip(p);
        if (!*p) break;
        if (isalpha((unsigned char)*p)) cmd = *p++;
        else if (!cmd) break;
        int rel = islower((unsigned char)cmd);
        char C = (char)toupper((unsigned char)cmd);
        float a[7];
        if (C == 'Z') {
            add(sx, sy, 0);
            cx = sx; cy = sy;
            last = 'Z';
            cmd = 0;
            continue;
        } else if (C == 'M' || C == 'L' || C == 'T') {
            if (!number(&p, &a[0]) || !number(&p, &a[1])) break;
            if (rel) { a[0] += cx; a[1] += cy; }
            add(a[0], a[1], C == 'M');
            if (C == 'M') { sx = a[0]; sy = a[1]; cmd = rel ? 'l' : 'L'; }
            cx = a[0]; cy = a[1];
        } else if (C == 'H') {
            if (!number(&p, &a[0])) break;
            cx = rel ? cx + a[0] : a[0];
            add(cx, cy, 0);
        } else if (C == 'V') {
            if (!number(&p, &a[0])) break;
            cy = rel ? cy + a[0] : a[0];
            add(cx, cy, 0);
        } else if (C == 'A') {
            if (!number(&p, &a[0]) || !number(&p, &a[1]) || !number(&p, &a[2]) || !flag(&p, &a[3]) ||
                !flag(&p, &a[4]) || !number(&p, &a[5]) || !number(&p, &a[6])) break;
            if (rel) { a[5] += cx; a[6] += cy; }
            arc_to(cx, cy, a[0], a[1], a[2], (int)a[3], (int)a[4], a[5], a[6]);
            cx = a[5]; cy = a[6];
        } else if (C == 'C' || C == 'S') {
            float x1, y1;
            if (C == 'C') {
                if (!number(&p, &a[0]) || !number(&p, &a[1])) break;
                x1 = rel ? cx + a[0] : a[0];
                y1 = rel ? cy + a[1] : a[1];
            } else {
                int smooth = last == 'C' || last == 'S';
                x1 = smooth ? 2 * cx - lcx : cx;
                y1 = smooth ? 2 * cy - lcy : cy;
            }
            if (!number(&p, &a[2]) || !number(&p, &a[3]) || !number(&p, &a[4]) || !number(&p, &a[5])) break;
            float x2 = rel ? cx + a[2] : a[2], y2 = rel ? cy + a[3] : a[3];
            float x3 = rel ? cx + a[4] : a[4], y3 = rel ? cy + a[5] : a[5];
            cubic(cx, cy, x1, y1, x2, y2, x3, y3);
            lcx = x2; lcy = y2;
            cx = x3; cy = y3;
        } else if (C == 'Q') {
            if (!number(&p, &a[0]) || !number(&p, &a[1]) || !number(&p, &a[2]) || !number(&p, &a[3])) break;
            float qx = rel ? cx + a[0] : a[0], qy = rel ? cy + a[1] : a[1];
            float x3 = rel ? cx + a[2] : a[2], y3 = rel ? cy + a[3] : a[3];
            cubic(cx, cy, cx + 2.0f / 3 * (qx - cx), cy + 2.0f / 3 * (qy - cy),
                  x3 + 2.0f / 3 * (qx - x3), y3 + 2.0f / 3 * (qy - y3), x3, y3);
            cx = x3; cy = y3;
        } else if (C == 'O') {
            if (!number(&p, &a[0]) || !number(&p, &a[1]) || !number(&p, &a[2])) break;
            circle(a[0], a[1], a[2]);
            cmd = 0;
        } else if (C == 'R') {
            if (!number(&p, &a[0]) || !number(&p, &a[1]) || !number(&p, &a[2]) || !number(&p, &a[3]) ||
                !number(&p, &a[4])) break;
            round_rect(a[0], a[1], a[2], a[3], a[4]);
            cmd = 0;
        } else break;
        last = C;
    }
}

static void stroke_points(float x, float y, float scale, float stroke, Color color, float fraction) {
    float total = 0;
    if (fraction < 1.0f) {
        for (int i = 1; i < npts; ++i)
            if (!pts[i].move) total += hypotf(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
    }
    float budget = total * fraction;
    for (int i = 1; i < npts; ++i) {
        if (pts[i].move) continue;
        float ax = pts[i - 1].x, ay = pts[i - 1].y, bx = pts[i].x, by = pts[i].y;
        if (fraction < 1.0f) {
            float len = hypotf(bx - ax, by - ay);
            if (budget <= 0) break;
            if (len > budget) {
                float t = budget / len;
                bx = ax + (bx - ax) * t;
                by = ay + (by - ay) * t;
            }
            budget -= len;
        }
        gfx_line(x + ax * scale, y + ay * scale, x + bx * scale, y + by * scale, stroke, color);
    }
    /* punti isolati (es. "h.01") */
    for (int i = 0; i < npts; ++i) {
        if (pts[i].move && (i + 1 >= npts || pts[i + 1].move))
            gfx_circle(x + pts[i].x * scale, y + pts[i].y * scale, stroke * 0.5f, color);
    }
}

void svg_path_draw(const char *d, float x, float y, float scale, float stroke, Color color) {
    parse(d);
    stroke_points(x, y, scale, stroke, color, 1.0f);
}

void icon_draw(IconId id, float x, float y, float size, float stroke, Color color) {
    if ((int)id < 0 || id >= ICON_COUNT || !icon_paths[id]) return;
    float scale = size / 24.0f;
    svg_path_draw(icon_paths[id], x, y, scale, stroke * scale, color);
}

void logo_draw(float x, float y, float width, float time, Color ink, Color accent, int animate) {
    float s = width / 120.0f;
    float stroke = 7 * s;
    parse("M60 100 L33 84 A47 47 0 1 1 87 84 Z");
    float draw = animate ? fminf(1.0f, time / 1.4f) : 1.0f;
    draw = 1 - (1 - draw) * (1 - draw);
    stroke_points(x, y, s, stroke, ink, draw);
    float minute = animate ? time / 6.0f * 2 * (float)M_PI : 0;
    float hour = animate ? time / 48.0f * 2 * (float)M_PI : 0;
    /* lancette: ruotano attorno a (60,46) */
    float mx = 0 * cosf(minute) - (-26) * sinf(minute), my = 0 * sinf(minute) + (-26) * cosf(minute);
    float hx = 16 * cosf(hour) - 12 * sinf(hour), hy = 16 * sinf(hour) + 12 * cosf(hour);
    gfx_line(x + 60 * s, y + 46 * s, x + (60 + hx) * s, y + (46 + hy) * s, stroke, ink);
    gfx_line(x + 60 * s, y + 46 * s, x + (60 + mx) * s, y + (46 + my) * s, stroke, ink);
    float bob = animate ? (1 - cosf(time / 2.0f * 2 * (float)M_PI)) * 0.5f : 0;
    Color chev = col_alpha(accent, 1.0f - 0.55f * bob);
    float dy = 5 * bob;
    gfx_line(x + 36 * s, y + (108 + dy) * s, x + 60 * s, y + (122 + dy) * s, stroke, chev);
    gfx_line(x + 60 * s, y + (122 + dy) * s, x + 84 * s, y + (108 + dy) * s, stroke, chev);
}
