/* Encoder QR Model 2 (versioni 1-40, modalità byte), costruito sulla specifica ISO/IEC 18004. */
#include "qr.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const signed char ECC_PER_BLOCK[4][41] = {
    {-1, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {-1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28},
    {-1, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {-1, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
};
static const signed char NUM_BLOCKS[4][41] = {
    {-1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25},
    {-1, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49},
    {-1, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68},
    {-1, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81},
};
static const int FORMAT_BITS[4] = {1, 0, 3, 2};

typedef struct {
    int size;
    unsigned char *m;     /* scuro */
    unsigned char *f;     /* modulo di funzione */
} Grid;

static void set_fn(Grid *g, int x, int y, int dark) {
    g->m[y * g->size + x] = (unsigned char)(dark != 0);
    g->f[y * g->size + x] = 1;
}

static int raw_modules(int ver) {
    int r = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        int n = ver / 7 + 2;
        r -= (25 * n - 10) * n - 55;
        if (ver >= 7) r -= 36;
    }
    return r;
}

static int data_codewords(int ver, int ecc) {
    return raw_modules(ver) / 8 - ECC_PER_BLOCK[ecc][ver] * NUM_BLOCKS[ecc][ver];
}

static int align_positions(int ver, int out[7]) {
    if (ver == 1) return 0;
    int n = ver / 7 + 2;
    int step = (ver * 8 + n * 3 + 5) / (n * 4 - 4) * 2;
    out[0] = 6;
    for (int i = n - 1, pos = ver * 4 + 10; i >= 1; --i, pos -= step) out[i] = pos;
    return n;
}

static unsigned char gf_mul(unsigned char x, unsigned char y) {
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return (unsigned char)z;
}

static void rs_divisor(int degree, unsigned char *out) {
    memset(out, 0, (size_t)degree);
    out[degree - 1] = 1;
    unsigned char root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j) {
            out[j] = gf_mul(out[j], root);
            if (j + 1 < degree) out[j] ^= out[j + 1];
        }
        root = gf_mul(root, 0x02);
    }
}

static void rs_remainder(const unsigned char *data, int len, const unsigned char *div, int degree, unsigned char *out) {
    memset(out, 0, (size_t)degree);
    for (int i = 0; i < len; ++i) {
        unsigned char factor = data[i] ^ out[0];
        memmove(out, out + 1, (size_t)degree - 1);
        out[degree - 1] = 0;
        for (int j = 0; j < degree; ++j) out[j] ^= gf_mul(div[j], factor);
    }
}

static void draw_format(Grid *g, int ecc, int mask) {
    int data = FORMAT_BITS[ecc] << 3 | mask, rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = (data << 10 | rem) ^ 0x5412, s = g->size;
    for (int i = 0; i <= 5; ++i) set_fn(g, 8, i, (bits >> i) & 1);
    set_fn(g, 8, 7, (bits >> 6) & 1);
    set_fn(g, 8, 8, (bits >> 7) & 1);
    set_fn(g, 7, 8, (bits >> 8) & 1);
    for (int i = 9; i < 15; ++i) set_fn(g, 14 - i, 8, (bits >> i) & 1);
    for (int i = 0; i < 8; ++i) set_fn(g, s - 1 - i, 8, (bits >> i) & 1);
    for (int i = 8; i < 15; ++i) set_fn(g, 8, s - 15 + i, (bits >> i) & 1);
    set_fn(g, 8, s - 8, 1);
}

static void draw_function_patterns(Grid *g, int ver, int ecc) {
    int s = g->size;
    for (int i = 0; i < s; ++i) {
        set_fn(g, 6, i, i % 2 == 0);
        set_fn(g, i, 6, i % 2 == 0);
    }
    const int centers[3][2] = {{3, 3}, {s - 4, 3}, {3, s - 4}};
    for (int c = 0; c < 3; ++c)
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                int x = centers[c][0] + dx, y = centers[c][1] + dy;
                int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
                if (x >= 0 && x < s && y >= 0 && y < s) set_fn(g, x, y, d != 2 && d != 4);
            }
    int pos[7], n = align_positions(ver, pos);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
                    set_fn(g, pos[i] + dx, pos[j] + dy, d != 1);
                }
        }
    draw_format(g, ecc, 0);
    if (ver >= 7) {
        int rem = ver;
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        long bits = (long)ver << 12 | rem;
        for (int i = 0; i < 18; ++i) {
            int bit = (bits >> i) & 1, a = s - 11 + i % 3, b = i / 3;
            set_fn(g, a, b, bit);
            set_fn(g, b, a, bit);
        }
    }
}

static int mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static void apply_mask(Grid *g, int mask) {
    for (int y = 0; y < g->size; ++y)
        for (int x = 0; x < g->size; ++x)
            if (!g->f[y * g->size + x] && mask_bit(mask, x, y)) g->m[y * g->size + x] ^= 1;
}

static long penalty(const Grid *g) {
    int s = g->size;
    long score = 0;
    const unsigned char *m = g->m;
    for (int pass = 0; pass < 2; ++pass) {
        for (int a = 0; a < s; ++a) {
            int run = 0, color = -1;
            for (int b = 0; b < s; ++b) {
                int v = pass ? m[b * s + a] : m[a * s + b];
                if (v == color) {
                    run++;
                    if (run == 5) score += 3;
                    else if (run > 5) score++;
                } else {
                    color = v;
                    run = 1;
                }
            }
            for (int b = 0; b + 10 < s; ++b) {
                static const unsigned char p1[11] = {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0};
                int match1 = 1, match2 = 1;
                for (int k = 0; k < 11; ++k) {
                    int v = pass ? m[(b + k) * s + a] : m[a * s + b + k];
                    if (v != p1[k]) match1 = 0;
                    if (v != p1[10 - k]) match2 = 0;
                }
                score += 40 * (match1 + match2);
            }
        }
    }
    for (int y = 0; y + 1 < s; ++y)
        for (int x = 0; x + 1 < s; ++x) {
            int c = m[y * s + x];
            if (c == m[y * s + x + 1] && c == m[(y + 1) * s + x] && c == m[(y + 1) * s + x + 1]) score += 3;
        }
    long dark = 0, total = (long)s * s;
    for (long i = 0; i < total; ++i) dark += m[i];
    long k = (labs(dark * 20 - total * 10) + total - 1) / total - 1;
    score += k * 10;
    return score;
}

int ct_qr_encode(const char *text, int ecc, CtQr *qr) {
    if (!text || !qr || ecc < 0 || ecc > 3) return 0;
    size_t len = strlen(text);
    if (len == 0) return 0;
    int ver;
    for (ver = 1; ver <= 40; ++ver) {
        int cc = ver < 10 ? 8 : 16;
        if (4 + cc + (long)len * 8 <= (long)data_codewords(ver, ecc) * 8) break;
    }
    if (ver > 40) return 0;
    int cap = data_codewords(ver, ecc);
    unsigned char *data = calloc((size_t)cap, 1);
    if (!data) return 0;
    long bit = 0;
#define PUT(value, count) do { for (int _i = (count) - 1; _i >= 0; --_i, ++bit) \
        if (((value) >> _i) & 1) data[bit >> 3] |= (unsigned char)(0x80 >> (bit & 7)); } while (0)
    PUT(4, 4);
    PUT((long)len, ver < 10 ? 8 : 16);
    for (size_t i = 0; i < len; ++i) PUT((unsigned char)text[i], 8);
    long capacity = (long)cap * 8;
    long term = capacity - bit < 4 ? capacity - bit : 4;
    bit += term;
    bit = (bit + 7) & ~7L;
    for (int pad = 0xEC; bit < capacity; pad ^= 0xEC ^ 0x11) PUT(pad, 8);
#undef PUT

    int blocks = NUM_BLOCKS[ecc][ver], ecc_len = ECC_PER_BLOCK[ecc][ver];
    int raw = raw_modules(ver) / 8;
    int short_blocks = blocks - raw % blocks, short_len = raw / blocks;
    unsigned char divisor[30], *all = malloc((size_t)raw), *block_store = malloc((size_t)blocks * (short_len + 1));
    if (!all || !block_store) { free(data); free(all); free(block_store); return 0; }
    rs_divisor(ecc_len, divisor);
    for (int i = 0, k = 0; i < blocks; ++i) {
        int dat_len = short_len - ecc_len + (i < short_blocks ? 0 : 1);
        unsigned char *b = block_store + (size_t)i * (short_len + 1);
        memcpy(b, data + k, (size_t)dat_len);
        int ecc_at = short_len + 1 - ecc_len;
        if (i < short_blocks) b[dat_len] = 0;
        rs_remainder(data + k, dat_len, divisor, ecc_len, b + ecc_at);
        k += dat_len;
    }
    int out = 0;
    for (int i = 0; i < short_len + 1; ++i)
        for (int j = 0; j < blocks; ++j)
            if (i != short_len - ecc_len || j >= short_blocks) all[out++] = block_store[(size_t)j * (short_len + 1) + i];
    free(block_store);
    free(data);

    int s = ver * 4 + 17;
    Grid g = {s, calloc((size_t)s * s, 1), calloc((size_t)s * s, 1)};
    if (!g.m || !g.f) { free(g.m); free(g.f); free(all); return 0; }
    draw_function_patterns(&g, ver, ecc);
    long i = 0, total_bits = (long)raw * 8;
    for (int right = s - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < s; ++vert)
            for (int j = 0; j < 2; ++j) {
                int x = right - j, upward = ((right + 1) & 2) == 0, y = upward ? s - 1 - vert : vert;
                if (!g.f[y * s + x] && i < total_bits) {
                    g.m[y * s + x] = (all[i >> 3] >> (7 - (i & 7))) & 1;
                    i++;
                }
            }
    }
    free(all);
    int best = 0;
    long best_score = -1;
    for (int mask = 0; mask < 8; ++mask) {
        apply_mask(&g, mask);
        draw_format(&g, ecc, mask);
        long p = penalty(&g);
        if (best_score < 0 || p < best_score) { best_score = p; best = mask; }
        apply_mask(&g, mask);
    }
    apply_mask(&g, best);
    draw_format(&g, ecc, best);
    qr->size = s;
    qr->version = ver;
    memset(qr->dark, 0, sizeof(qr->dark));
    for (int y = 0; y < s; ++y)
        for (int x = 0; x < s; ++x) qr->dark[y * CT_QR_MAX + x] = g.m[y * s + x];
    free(g.m);
    free(g.f);
    return 1;
}

int ct_qr_get(const CtQr *qr, int x, int y) {
    if (x < 0 || y < 0 || x >= qr->size || y >= qr->size) return 0;
    return qr->dark[y * CT_QR_MAX + x];
}

int ct_qr_in_finder(const CtQr *qr, int x, int y) {
    int s = qr->size;
    return (x < 7 && y < 7) || (x >= s - 7 && y < 7) || (x < 7 && y >= s - 7);
}

/* ---------- disegno con stili ---------- */

/* Copertura di un punto (u,v in [0,1]) in un modulo con angoli arrotondati.
   r[k] = raggio dell'angolo k (0 TL, 1 TR, 2 BR, 3 BL), in unità di modulo, fino a 1. */
static int inside_cell(float u, float v, const float r[4]) {
    if (u < 0 || v < 0 || u > 1 || v > 1) return 0;
    const float cu[4] = {0, 1, 1, 0}, cv[4] = {0, 0, 1, 1};
    for (int k = 0; k < 4; ++k) {
        float rr = r[k];
        if (rr <= 0) continue;
        float du = fabsf(u - cu[k]), dv = fabsf(v - cv[k]);
        if (du < rr && dv < rr) {
            float ex = rr - du, ey = rr - dv;
            if (ex * ex + ey * ey > rr * rr) return 0;
        }
    }
    return 1;
}

static void dot_radii(const CtQr *qr, int style, int x, int y, float r[4]) {
    int L = ct_qr_get(qr, x - 1, y) && !ct_qr_in_finder(qr, x - 1, y);
    int R = ct_qr_get(qr, x + 1, y) && !ct_qr_in_finder(qr, x + 1, y);
    int T = ct_qr_get(qr, x, y - 1) && !ct_qr_in_finder(qr, x, y - 1);
    int B = ct_qr_get(qr, x, y + 1) && !ct_qr_in_finder(qr, x, y + 1);
    r[0] = r[1] = r[2] = r[3] = 0;
    switch (style) {
    case QR_DOTS_DOTS:
        r[0] = r[1] = r[2] = r[3] = 0.5f;
        break;
    case QR_DOTS_ROUNDED:
    case QR_DOTS_EXTRA_ROUNDED: {
        int n = L + R + T + B;
        float big = style == QR_DOTS_EXTRA_ROUNDED && n == 2 ? 1.0f : 0.5f;
        if (!T && !L) r[0] = big;
        if (!T && !R) r[1] = big;
        if (!B && !R) r[2] = big;
        if (!B && !L) r[3] = big;
        if (n == 0) r[0] = r[1] = r[2] = r[3] = 0.5f;
        break;
    }
    case QR_DOTS_CLASSY:
    case QR_DOTS_CLASSY_ROUNDED: {
        float big = style == QR_DOTS_CLASSY_ROUNDED ? 1.0f : 0.5f;
        if (!L && !T) r[0] = big;
        if (!R && !B) r[2] = big;
        if (!L && !T && !R && !B) { r[0] = r[2] = big; }
        break;
    }
    default:
        break;
    }
}

static float corner_coverage(int style, float px, float py, float cx, float cy, float m, int inner) {
    /* px,py posizione in moduli; (cx,cy) centro del quadrato 7x7 */
    float dx = fabsf(px - cx), dy = fabsf(py - cy);
    if (style == QR_CORNER_DOT) {
        float d = sqrtf(dx * dx + dy * dy);
        if (inner) return d <= 1.5f;
        return d <= 3.5f && d >= 2.5f;
    }
    if (style == QR_CORNER_EXTRA_ROUNDED) {
        float outer = inner ? 1.5f : 3.5f, rad = inner ? 0.75f : 2.0f;
        float qx = dx - (outer - rad), qy = dy - (outer - rad);
        float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
        float sd_out = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - rad;
        if (inner) return sd_out <= 0;
        float hole = 2.5f, hr = 1.2f;
        float hx = dx - (hole - hr), hy = dy - (hole - hr);
        float hox = hx > 0 ? hx : 0, hoy = hy > 0 ? hy : 0;
        float sd_in = sqrtf(hox * hox + hoy * hoy) + fminf(fmaxf(hx, hy), 0) - hr;
        return sd_out <= 0 && sd_in > 0;
    }
    (void)m;
    float d = dx > dy ? dx : dy;
    if (inner) return d <= 1.5f;
    return d <= 3.5f && d >= 2.5f;
}

int ct_qr_render(const CtQr *qr, const CtQrStyle *st, int size_px, unsigned char *rgba) {
    if (!qr || !st || !rgba || size_px < 64) return 0;
    int n = qr->size;
    float margin = size_px * 32.0f / 1000.0f;
    float cell = floorf((size_px - 2 * margin) / n);
    if (cell < 1) cell = (size_px - 2 * margin) / n;
    float origin = (size_px - cell * n) * 0.5f;
    /* area del logo (come imageSize 0.4 + hideBackgroundDots) */
    int logo_x0 = 0, logo_y0 = 0, logo_x1 = -1, logo_y1 = -1;
    float lx = 0, ly = 0, lw = 0, lh = 0;
    if (st->logo && st->logo_w > 0 && st->logo_h > 0) {
        float max_area = n * n * 0.4f * 0.25f;
        float aspect = (float)st->logo_w / st->logo_h;
        float hm = sqrtf(max_area / aspect), wm = hm * aspect;
        int wmod = (int)floorf(wm), hmod = (int)floorf(hm);
        if (wmod % 2 == 0) wmod--;
        if (hmod % 2 == 0) hmod--;
        if (wmod < 1) wmod = 1;
        if (hmod < 1) hmod = 1;
        logo_x0 = (n - wmod) / 2;
        logo_y0 = (n - hmod) / 2;
        logo_x1 = logo_x0 + wmod - 1;
        logo_y1 = logo_y0 + hmod - 1;
        float pad = cell * 32.0f / 1000.0f * n / 3.0f;
        if (pad > cell) pad = cell;
        float bw = wmod * cell - 2 * pad, bh = hmod * cell - 2 * pad;
        if (bw / bh > aspect) { lh = bh; lw = bh * aspect; } else { lw = bw; lh = bw / aspect; }
        lx = origin + logo_x0 * cell + (wmod * cell - lw) * 0.5f;
        ly = origin + logo_y0 * cell + (hmod * cell - lh) * 0.5f;
    }
    const int SS = 3;
    for (int py = 0; py < size_px; ++py) {
        for (int pxl = 0; pxl < size_px; ++pxl) {
            int hits = 0;
            for (int sy = 0; sy < SS; ++sy)
                for (int sx = 0; sx < SS; ++sx) {
                    float fx = (pxl + (sx + 0.5f) / SS - origin) / cell;
                    float fy = (py + (sy + 0.5f) / SS - origin) / cell;
                    int mx = (int)floorf(fx), my = (int)floorf(fy);
                    if (mx < 0 || my < 0 || mx >= n || my >= n) continue;
                    if (ct_qr_in_finder(qr, mx, my)) {
                        float cx = mx < 7 ? 3.5f : n - 3.5f;
                        float cy = my < 7 ? 3.5f : n - 3.5f;
                        if (corner_coverage(st->corners, fx, fy, cx, cy, cell, 0) ||
                            corner_coverage(st->corners, fx, fy, cx, cy, cell, 1)) hits++;
                        continue;
                    }
                    if (!ct_qr_get(qr, mx, my)) continue;
                    if (mx >= logo_x0 && mx <= logo_x1 && my >= logo_y0 && my <= logo_y1) continue;
                    float r[4];
                    dot_radii(qr, st->dots, mx, my, r);
                    if (inside_cell(fx - mx, fy - my, r)) hits++;
                }
            float a = (float)hits / (SS * SS);
            unsigned char *o = rgba + ((size_t)py * size_px + pxl) * 4;
            for (int k = 0; k < 3; ++k) o[k] = (unsigned char)lroundf(st->bg[k] * (1 - a) + st->fg[k] * a);
            o[3] = 255;
        }
    }
    if (lw > 0) {
        int x0 = (int)floorf(lx), y0 = (int)floorf(ly), x1 = (int)ceilf(lx + lw), y1 = (int)ceilf(ly + lh);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                if (x < 0 || y < 0 || x >= size_px || y >= size_px) continue;
                float u = (x + 0.5f - lx) / lw * st->logo_w - 0.5f, v = (y + 0.5f - ly) / lh * st->logo_h - 0.5f;
                int iu = (int)floorf(u), iv = (int)floorf(v);
                float fu = u - iu, fv = v - iv, c[4] = {0, 0, 0, 0};
                for (int k = 0; k < 4; ++k) {
                    int su = iu + (k & 1), sv = iv + (k >> 1);
                    if (su < 0) su = 0;
                    if (sv < 0) sv = 0;
                    if (su >= st->logo_w) su = st->logo_w - 1;
                    if (sv >= st->logo_h) sv = st->logo_h - 1;
                    float w = ((k & 1) ? fu : 1 - fu) * ((k >> 1) ? fv : 1 - fv);
                    const unsigned char *p = st->logo + ((size_t)sv * st->logo_w + su) * 4;
                    float pa = p[3] / 255.0f;
                    for (int ch = 0; ch < 3; ++ch) c[ch] += p[ch] * pa * w;
                    c[3] += pa * w;
                }
                unsigned char *o = rgba + ((size_t)y * size_px + x) * 4;
                for (int ch = 0; ch < 3; ++ch) {
                    float v2 = c[ch] + o[ch] * (1 - c[3]);
                    o[ch] = (unsigned char)(v2 > 255 ? 255 : v2 < 0 ? 0 : v2);
                }
            }
    }
    return 1;
}
