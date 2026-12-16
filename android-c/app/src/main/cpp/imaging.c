#include "imaging.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int img_alloc(Image *img, int w, int h) {
    img->w = img->h = 0;
    img->px = NULL;
    if (w <= 0 || h <= 0 || (int64_t)w * h > 120000000) return 0;
    img->px = calloc((size_t)w * h, 4);
    if (!img->px) return 0;
    img->w = w;
    img->h = h;
    return 1;
}

void img_free(Image *img) {
    if (!img) return;
    free(img->px);
    img->px = NULL;
    img->w = img->h = 0;
}

int img_copy(const Image *src, Image *dst) {
    if (!img_alloc(dst, src->w, src->h)) return 0;
    memcpy(dst->px, src->px, (size_t)src->w * src->h * 4);
    return 1;
}

static unsigned char clamp8(float v) {
    return (unsigned char)(v <= 0 ? 0 : v >= 255 ? 255 : (int)(v + 0.5f));
}

static void store_premultiplied(const float *p, unsigned char *out) {
    float a = p[3];
    if (a <= 0.5f) {
        out[0] = out[1] = out[2] = out[3] = 0;
        return;
    }
    float k = 255.0f / a;
    out[0] = clamp8(p[0] * k);
    out[1] = clamp8(p[1] * k);
    out[2] = clamp8(p[2] * k);
    out[3] = clamp8(a);
}

/* Ricampionamento separabile con filtro triangolare (bilineare che media in riduzione). */
typedef struct { int start, count; float *w; } Contrib;

static Contrib *contributions(int src_len, int dst_len) {
    Contrib *c = calloc((size_t)dst_len, sizeof(Contrib));
    if (!c) return NULL;
    float scale = (float)dst_len / src_len;
    float support = scale < 1 ? 1.0f / scale : 1.0f;
    for (int i = 0; i < dst_len; ++i) {
        float center = (i + 0.5f) / scale - 0.5f;
        int lo = (int)floorf(center - support) + 1, hi = (int)ceilf(center + support) - 1;
        if (lo < 0) lo = 0;
        if (hi > src_len - 1) hi = src_len - 1;
        if (hi < lo) hi = lo;
        c[i].start = lo;
        c[i].count = hi - lo + 1;
        c[i].w = malloc(sizeof(float) * (size_t)c[i].count);
        if (!c[i].w) return c;
        float total = 0;
        for (int k = 0; k < c[i].count; ++k) {
            float d = fabsf((lo + k) - center) / support;
            float w = d < 1 ? 1 - d : 0;
            c[i].w[k] = w;
            total += w;
        }
        if (total <= 0) {
            int nearest = (int)lroundf(center);
            if (nearest < lo) nearest = lo;
            if (nearest > hi) nearest = hi;
            for (int k = 0; k < c[i].count; ++k) c[i].w[k] = (lo + k == nearest);
            total = 1;
        }
        for (int k = 0; k < c[i].count; ++k) c[i].w[k] /= total;
    }
    return c;
}

static void free_contrib(Contrib *c, int n) {
    if (!c) return;
    for (int i = 0; i < n; ++i) free(c[i].w);
    free(c);
}

static void load_premul(const unsigned char *s, float *d) {
    float a = s[3] / 255.0f;
    d[0] = s[0] * a; d[1] = s[1] * a; d[2] = s[2] * a; d[3] = (float)s[3];
}

int img_resize(const Image *src, int w, int h, Image *dst) {
    if (!src->px || w <= 0 || h <= 0) return 0;
    if (w == src->w && h == src->h) return img_copy(src, dst);
    /* una riga alla volta: prima il filtro verticale, poi quello orizzontale */
    float *row = malloc((size_t)src->w * 4 * sizeof(float));
    Contrib *cx = contributions(src->w, w), *cy = contributions(src->h, h);
    int ok = row && cx && cy && img_alloc(dst, w, h);
    for (int i = 0; ok && i < w; ++i) if (!cx[i].w) ok = 0;
    for (int i = 0; ok && i < h; ++i) if (!cy[i].w) ok = 0;
    if (ok) {
        for (int y = 0; y < h; ++y) {
            memset(row, 0, (size_t)src->w * 4 * sizeof(float));
            for (int k = 0; k < cy[y].count; ++k) {
                const unsigned char *line = src->px + (size_t)(cy[y].start + k) * src->w * 4;
                float wk = cy[y].w[k];
                for (int x = 0; x < src->w; ++x) {
                    float p[4];
                    load_premul(line + (size_t)x * 4, p);
                    float *r = row + (size_t)x * 4;
                    r[0] += p[0] * wk; r[1] += p[1] * wk; r[2] += p[2] * wk; r[3] += p[3] * wk;
                }
            }
            for (int x = 0; x < w; ++x) {
                float acc[4] = {0, 0, 0, 0};
                for (int k = 0; k < cx[x].count; ++k) {
                    const float *s = row + (size_t)(cx[x].start + k) * 4;
                    float wk = cx[x].w[k];
                    acc[0] += s[0] * wk; acc[1] += s[1] * wk; acc[2] += s[2] * wk; acc[3] += s[3] * wk;
                }
                store_premultiplied(acc, dst->px + ((size_t)y * w + x) * 4);
            }
        }
    } else if (dst->px) img_free(dst);
    free(row);
    free_contrib(cx, w);
    free_contrib(cy, h);
    return ok;
}

int img_fit(const Image *src, int max_side, Image *dst) {
    int m = src->w > src->h ? src->w : src->h;
    if (m <= max_side) return img_copy(src, dst);
    float k = (float)max_side / m;
    int w = (int)lroundf(src->w * k), h = (int)lroundf(src->h * k);
    return img_resize(src, w < 1 ? 1 : w, h < 1 ? 1 : h, dst);
}

int img_crop(const Image *src, int x, int y, int w, int h, Image *dst) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > src->w) w = src->w - x;
    if (y + h > src->h) h = src->h - y;
    if (w <= 0 || h <= 0 || !img_alloc(dst, w, h)) return 0;
    for (int r = 0; r < h; ++r)
        memcpy(dst->px + (size_t)r * w * 4, src->px + ((size_t)(y + r) * src->w + x) * 4, (size_t)w * 4);
    return 1;
}

int img_flip(const Image *src, int horizontal, int vertical, Image *dst) {
    if (!img_alloc(dst, src->w, src->h)) return 0;
    for (int y = 0; y < src->h; ++y) {
        int sy = vertical ? src->h - 1 - y : y;
        for (int x = 0; x < src->w; ++x) {
            int sx = horizontal ? src->w - 1 - x : x;
            memcpy(dst->px + ((size_t)y * src->w + x) * 4, src->px + ((size_t)sy * src->w + sx) * 4, 4);
        }
    }
    return 1;
}

int img_rotate(const Image *src, float degrees, Image *dst) {
    float norm = fmodf(degrees, 360.0f);
    if (norm < 0) norm += 360.0f;
    int quarter = -1;
    for (int q = 0; q < 4; ++q) if (fabsf(norm - q * 90.0f) < 0.001f) quarter = q;
    if (quarter == 0) return img_copy(src, dst);
    if (quarter > 0) {
        int w = quarter == 2 ? src->w : src->h, h = quarter == 2 ? src->h : src->w;
        if (!img_alloc(dst, w, h)) return 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int sx, sy;
                if (quarter == 1) { sx = y; sy = src->h - 1 - x; }
                else if (quarter == 2) { sx = src->w - 1 - x; sy = src->h - 1 - y; }
                else { sx = src->w - 1 - y; sy = x; }
                memcpy(dst->px + ((size_t)y * w + x) * 4, src->px + ((size_t)sy * src->w + sx) * 4, 4);
            }
        return 1;
    }
    float rad = degrees * (float)M_PI / 180.0f, c = cosf(rad), s = sinf(rad);
    int w = (int)ceilf(fabsf(src->w * c) + fabsf(src->h * s));
    int h = (int)ceilf(fabsf(src->w * s) + fabsf(src->h * c));
    if (!img_alloc(dst, w, h)) return 0;
    float cx = w * 0.5f, cy = h * 0.5f, scx = src->w * 0.5f, scy = src->h * 0.5f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float u = c * dx + s * dy + scx - 0.5f, v = -s * dx + c * dy + scy - 0.5f;
            int iu = (int)floorf(u), iv = (int)floorf(v);
            float fu = u - iu, fv = v - iv, acc[4] = {0, 0, 0, 0};
            for (int k = 0; k < 4; ++k) {
                int su = iu + (k & 1), sv = iv + (k >> 1);
                if (su < 0 || sv < 0 || su >= src->w || sv >= src->h) continue;
                float wk = ((k & 1) ? fu : 1 - fu) * ((k >> 1) ? fv : 1 - fv);
                float sp[4];
                load_premul(src->px + ((size_t)sv * src->w + su) * 4, sp);
                acc[0] += sp[0] * wk; acc[1] += sp[1] * wk; acc[2] += sp[2] * wk; acc[3] += sp[3] * wk;
            }
            store_premultiplied(acc, dst->px + ((size_t)y * w + x) * 4);
        }
    return 1;
}

/* Sfocatura gaussiana (sigma = raggio CSS) su dati premoltiplicati a 8 bit, riga per riga. */
static void blur_rgba(unsigned char *px, int w, int h, float sigma) {
    int radius = (int)ceilf(sigma * 3);
    if (radius < 1) return;
    float *kernel = malloc(sizeof(float) * (size_t)(2 * radius + 1));
    int line = w > h ? w : h;
    float *src = malloc(sizeof(float) * 4 * (size_t)line);
    if (!kernel || !src) { free(kernel); free(src); return; }
    float total = 0;
    for (int i = -radius; i <= radius; ++i) total += kernel[i + radius] = expf(-(i * i) / (2 * sigma * sigma));
    for (int i = 0; i <= 2 * radius; ++i) kernel[i] /= total;
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; ++i) {
        unsigned a = px[i * 4 + 3];
        for (int k = 0; k < 3; ++k) px[i * 4 + k] = (unsigned char)((px[i * 4 + k] * a + 127) / 255);
    }
    for (int pass = 0; pass < 2; ++pass) {
        int lines = pass ? w : h, len = pass ? h : w;
        size_t step = pass ? (size_t)w * 4 : 4;
        for (int l = 0; l < lines; ++l) {
            unsigned char *base = pass ? px + (size_t)l * 4 : px + (size_t)l * w * 4;
            for (int i = 0; i < len; ++i)
                for (int k = 0; k < 4; ++k) src[i * 4 + k] = base[i * step + k];
            for (int i = 0; i < len; ++i) {
                float acc[4] = {0, 0, 0, 0};
                for (int k = -radius; k <= radius; ++k) {
                    int j = i + k;
                    if (j < 0) j = 0;
                    if (j >= len) j = len - 1;
                    const float *s = src + (size_t)j * 4;
                    float wk = kernel[k + radius];
                    acc[0] += s[0] * wk; acc[1] += s[1] * wk; acc[2] += s[2] * wk; acc[3] += s[3] * wk;
                }
                for (int k = 0; k < 4; ++k) base[i * step + k] = clamp8(acc[k]);
            }
        }
    }
    for (size_t i = 0; i < n; ++i) {
        unsigned a = px[i * 4 + 3];
        if (!a) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 0; continue; }
        for (int k = 0; k < 3; ++k) {
            unsigned v = (px[i * 4 + k] * 255u + a / 2) / a;
            px[i * 4 + k] = (unsigned char)(v > 255 ? 255 : v);
        }
    }
    free(kernel);
    free(src);
}

int img_filter(const Image *src, const FilterParams *f, Image *dst) {
    if (!img_alloc(dst, src->w, src->h)) return 0;
    float b = f->brightness / 100.0f, c = f->contrast / 100.0f, s = f->saturate / 100.0f;
    float sp = fminf(fmaxf(f->sepia / 100.0f, 0), 1);
    /* matrici dei filtri CSS (Filter Effects Module Level 1) */
    float sat[9] = {
        0.213f + 0.787f * s, 0.715f - 0.715f * s, 0.072f - 0.072f * s,
        0.213f - 0.213f * s, 0.715f + 0.285f * s, 0.072f - 0.072f * s,
        0.213f - 0.213f * s, 0.715f - 0.715f * s, 0.072f + 0.928f * s,
    };
    float sep[9] = {
        0.393f + 0.607f * (1 - sp), 0.769f - 0.769f * (1 - sp), 0.189f - 0.189f * (1 - sp),
        0.349f - 0.349f * (1 - sp), 0.686f + 0.314f * (1 - sp), 0.168f - 0.168f * (1 - sp),
        0.272f - 0.272f * (1 - sp), 0.534f - 0.534f * (1 - sp), 0.131f + 0.869f * (1 - sp),
    };
    size_t n = (size_t)src->w * src->h;
    for (size_t i = 0; i < n; ++i) {
        const unsigned char *in = src->px + i * 4;
        float v[3] = {in[0] / 255.0f, in[1] / 255.0f, in[2] / 255.0f};
        for (int k = 0; k < 3; ++k) {
            v[k] *= b;
            if (v[k] > 1) v[k] = 1;
            v[k] = (v[k] - 0.5f) * c + 0.5f;
            v[k] = fminf(fmaxf(v[k], 0), 1);
        }
        float t[3];
        for (int r = 0; r < 3; ++r) t[r] = fminf(fmaxf(sat[r * 3] * v[0] + sat[r * 3 + 1] * v[1] + sat[r * 3 + 2] * v[2], 0), 1);
        for (int r = 0; r < 3; ++r) v[r] = fminf(fmaxf(sep[r * 3] * t[0] + sep[r * 3 + 1] * t[1] + sep[r * 3 + 2] * t[2], 0), 1);
        unsigned char *out = dst->px + i * 4;
        out[0] = clamp8(v[0] * 255);
        out[1] = clamp8(v[1] * 255);
        out[2] = clamp8(v[2] * 255);
        out[3] = in[3];
    }
    if (f->blur > 0.05f) blur_rgba(dst->px, dst->w, dst->h, f->blur);
    return 1;
}

int img_colorize(const Image *src, const unsigned char rgb[3], Image *dst) {
    if (!img_alloc(dst, src->w, src->h)) return 0;
    size_t n = (size_t)src->w * src->h;
    for (size_t i = 0; i < n; ++i) {
        dst->px[i * 4 + 0] = rgb[0];
        dst->px[i * 4 + 1] = rgb[1];
        dst->px[i * 4 + 2] = rgb[2];
        dst->px[i * 4 + 3] = src->px[i * 4 + 3];
    }
    return 1;
}

int img_has_transparency(const Image *img) {
    size_t n = (size_t)img->w * img->h;
    for (size_t i = 0; i < n; ++i)
        if (img->px[i * 4 + 3] < 250) return 1;
    return 0;
}
