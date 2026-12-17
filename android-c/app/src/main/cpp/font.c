#include "font.h"
#include "platform.h"

#include <android/bitmap.h>
#include <android/log.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CronoFont", __VA_ARGS__)

#define ATLAS 2048
#define TABLE 8192
#define PAD 3
#define CELL 512
#define WEIGHTS 6

typedef struct {
    uint64_t key;
    unsigned short x, y, w, h;
    float advance;   /* px */
    int used;
} Glyph;

typedef struct {
    int size_px;
    int weight;
    int ascent;      /* px, positivo */
    int descent;     /* px */
    int used;
} Metrics;

static Glyph table[TABLE];
static int table_count;
static Metrics metrics[96];
static GLuint atlas;
static int shelf_x, shelf_y, shelf_h;
static unsigned char *scratch;
static int bold_boost;

static jobject paints[WEIGHTS];
static const int weight_values[WEIGHTS] = {400, 500, 600, 700, 800, 900};
static jobject bitmap, canvas;
static jmethodID m_set_text_size, m_measure, m_draw_text, m_erase, m_metrics;
static jfieldID f_ascent, f_descent;

static int weight_index(int weight) {
    weight += bold_boost ? 200 : 0;
    int best = 0;
    for (int i = 1; i < WEIGHTS; ++i)
        if (abs(weight_values[i] - weight) < abs(weight_values[best] - weight)) best = i;
    return best;
}

void font_set_bold_boost(int boost) {
    if (boost == bold_boost) return;
    bold_boost = boost;
}

static int java_init(void) {
    JNIEnv *env = platform_env();
    if (!env) return 0;
    if (bitmap) return 1;
    jclass typeface_class = (*env)->FindClass(env, "android/graphics/Typeface");
    jclass paint_class = (*env)->FindClass(env, "android/graphics/Paint");
    jclass bitmap_class = (*env)->FindClass(env, "android/graphics/Bitmap");
    jclass config_class = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jclass canvas_class = (*env)->FindClass(env, "android/graphics/Canvas");
    jclass metrics_class = (*env)->FindClass(env, "android/graphics/Paint$FontMetrics");
    if (platform_jni_check() || !typeface_class || !paint_class || !bitmap_class || !config_class ||
        !canvas_class || !metrics_class) return 0;
    jfieldID default_field = (*env)->GetStaticFieldID(env, typeface_class, "DEFAULT", "Landroid/graphics/Typeface;");
    jobject base = (*env)->GetStaticObjectField(env, typeface_class, default_field);
    jmethodID create = (*env)->GetStaticMethodID(env, typeface_class, "create",
        "(Landroid/graphics/Typeface;IZ)Landroid/graphics/Typeface;");
    jmethodID paint_new = (*env)->GetMethodID(env, paint_class, "<init>", "(I)V");
    jmethodID set_typeface = (*env)->GetMethodID(env, paint_class, "setTypeface",
        "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;");
    jmethodID set_color = (*env)->GetMethodID(env, paint_class, "setColor", "(I)V");
    m_set_text_size = (*env)->GetMethodID(env, paint_class, "setTextSize", "(F)V");
    m_measure = (*env)->GetMethodID(env, paint_class, "measureText", "(Ljava/lang/String;)F");
    m_metrics = (*env)->GetMethodID(env, paint_class, "getFontMetrics", "()Landroid/graphics/Paint$FontMetrics;");
    f_ascent = (*env)->GetFieldID(env, metrics_class, "ascent", "F");
    f_descent = (*env)->GetFieldID(env, metrics_class, "descent", "F");
    if (platform_jni_check()) return 0;
    for (int i = 0; i < WEIGHTS; ++i) {
        jobject face = (*env)->CallStaticObjectMethod(env, typeface_class, create, base, weight_values[i], JNI_FALSE);
        jobject paint = (*env)->NewObject(env, paint_class, paint_new, 1 | 128 /* ANTI_ALIAS | SUBPIXEL_TEXT */);
        if (platform_jni_check() || !paint) return 0;
        jobject old = (*env)->CallObjectMethod(env, paint, set_typeface, face);
        if (old) (*env)->DeleteLocalRef(env, old);
        (*env)->CallVoidMethod(env, paint, set_color, (jint)0xFFFFFFFF);
        paints[i] = (*env)->NewGlobalRef(env, paint);
        (*env)->DeleteLocalRef(env, paint);
        if (face) (*env)->DeleteLocalRef(env, face);
    }
    jfieldID alpha8 = (*env)->GetStaticFieldID(env, config_class, "ALPHA_8", "Landroid/graphics/Bitmap$Config;");
    jobject config = (*env)->GetStaticObjectField(env, config_class, alpha8);
    jmethodID create_bitmap = (*env)->GetStaticMethodID(env, bitmap_class, "createBitmap",
        "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bmp = (*env)->CallStaticObjectMethod(env, bitmap_class, create_bitmap, CELL, CELL, config);
    jmethodID canvas_new = (*env)->GetMethodID(env, canvas_class, "<init>", "(Landroid/graphics/Bitmap;)V");
    jobject cnv = bmp ? (*env)->NewObject(env, canvas_class, canvas_new, bmp) : NULL;
    m_draw_text = (*env)->GetMethodID(env, canvas_class, "drawText",
        "(Ljava/lang/String;FFLandroid/graphics/Paint;)V");
    m_erase = (*env)->GetMethodID(env, bitmap_class, "eraseColor", "(I)V");
    if (platform_jni_check() || !bmp || !cnv) return 0;
    bitmap = (*env)->NewGlobalRef(env, bmp);
    canvas = (*env)->NewGlobalRef(env, cnv);
    (*env)->DeleteLocalRef(env, bmp);
    (*env)->DeleteLocalRef(env, cnv);
    (*env)->DeleteLocalRef(env, config);
    if (base) (*env)->DeleteLocalRef(env, base);
    (*env)->DeleteLocalRef(env, typeface_class);
    (*env)->DeleteLocalRef(env, paint_class);
    (*env)->DeleteLocalRef(env, bitmap_class);
    (*env)->DeleteLocalRef(env, config_class);
    (*env)->DeleteLocalRef(env, canvas_class);
    (*env)->DeleteLocalRef(env, metrics_class);
    return 1;
}

static void reset_atlas(void) {
    memset(table, 0, sizeof(table));
    table_count = 0;
    shelf_x = shelf_y = shelf_h = 0;
    if (!atlas) {
        glGenTextures(1, &atlas);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, atlas);
    }
    unsigned char *zero = calloc((size_t)ATLAS * ATLAS, 1);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, ATLAS, ATLAS, 0, GL_ALPHA, GL_UNSIGNED_BYTE, zero);
    free(zero);
    glBindTexture(GL_TEXTURE_2D, 0);
}

int font_init(void) {
    if (!java_init()) return 0;
    if (!scratch) scratch = malloc((size_t)CELL * CELL);
    atlas = 0;
    reset_atlas();
    return scratch != NULL;
}

void font_release(void) {
    atlas = 0;
    memset(table, 0, sizeof(table));
    table_count = 0;
}

static int size_px(Font f) {
    int px = (int)lroundf(f.size * gfx_dp());
    if (px < 4) px = 4;
    if (px > 400) px = 400;
    return px;
}

static jstring make_string(JNIEnv *env, uint32_t cp) {
    jchar units[2];
    jsize n = 1;
    if (cp >= 0x10000) {
        cp -= 0x10000;
        units[0] = (jchar)(0xD800 + (cp >> 10));
        units[1] = (jchar)(0xDC00 + (cp & 0x3FF));
        n = 2;
    } else units[0] = (jchar)cp;
    return (*env)->NewString(env, units, n);
}

static const Metrics *get_metrics(int px, int widx) {
    unsigned slot = (unsigned)(px * 7 + widx) % 96;
    for (int probe = 0; probe < 96; ++probe) {
        Metrics *m = &metrics[(slot + probe) % 96];
        if (m->used && m->size_px == px && m->weight == widx) return m;
        if (!m->used) {
            JNIEnv *env = platform_env();
            m->used = 1;
            m->size_px = px;
            m->weight = widx;
            m->ascent = (int)ceilf(px * 0.95f);
            m->descent = (int)ceilf(px * 0.25f);
            if (env && paints[widx]) {
                (*env)->CallVoidMethod(env, paints[widx], m_set_text_size, (jfloat)px);
                jobject fm = (*env)->CallObjectMethod(env, paints[widx], m_metrics);
                if (!platform_jni_check() && fm) {
                    m->ascent = (int)ceilf(-(*env)->GetFloatField(env, fm, f_ascent));
                    m->descent = (int)ceilf((*env)->GetFloatField(env, fm, f_descent));
                    (*env)->DeleteLocalRef(env, fm);
                }
            }
            return m;
        }
    }
    static Metrics fallback;
    fallback.size_px = px;
    fallback.ascent = (int)ceilf(px * 0.95f);
    fallback.descent = (int)ceilf(px * 0.25f);
    return &fallback;
}

static Glyph *find_glyph(int px, int widx, uint32_t cp) {
    uint64_t key = ((uint64_t)px << 32) | ((uint64_t)widx << 24) | cp;
    uint32_t h = (uint32_t)((key * 0x9E3779B97F4A7C15ull) >> 51) & (TABLE - 1);
    for (int probe = 0; probe < TABLE; ++probe) {
        Glyph *g = &table[(h + probe) & (TABLE - 1)];
        if (g->used && g->key == key) return g;
        if (!g->used) {
            if (table_count > TABLE * 3 / 4) {
                reset_atlas();
                return find_glyph(px, widx, cp);
            }
            g->used = 1;
            g->key = key;
            table_count++;
            return g;
        }
    }
    return NULL;
}

static Glyph *glyph(int px, int widx, uint32_t cp) {
    Glyph *g = find_glyph(px, widx, cp);
    if (!g) return NULL;
    if (g->advance > 0 || g->w > 0) return g;
    JNIEnv *env = platform_env();
    jobject paint = paints[widx];
    if (!env || !paint || !bitmap) { g->advance = px * 0.55f; return g; }
    const Metrics *m = get_metrics(px, widx);
    (*env)->CallVoidMethod(env, paint, m_set_text_size, (jfloat)px);
    jstring s = make_string(env, cp);
    float advance = s ? (*env)->CallFloatMethod(env, paint, m_measure, s) : 0;
    if (platform_jni_check()) advance = px * 0.5f;
    g->advance = advance > 0 ? advance : 0.0001f;
    if (cp == ' ' || cp == '\t' || cp == 0xA0 || !s) {
        if (s) (*env)->DeleteLocalRef(env, s);
        return g;
    }
    int w = (int)ceilf(advance) + PAD * 2 + 2;
    int h = m->ascent + m->descent + PAD * 2;
    if (w > CELL) w = CELL;
    if (h > CELL) h = CELL;
    (*env)->CallVoidMethod(env, bitmap, m_erase, 0);
    (*env)->CallVoidMethod(env, canvas, m_draw_text, s, (jfloat)PAD, (jfloat)(PAD + m->ascent), paint);
    (*env)->DeleteLocalRef(env, s);
    if (platform_jni_check()) return g;
    AndroidBitmapInfo info;
    void *pixels = NULL;
    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS ||
        AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS || !pixels) return g;
    for (int y = 0; y < h; ++y) memcpy(scratch + (size_t)y * w, (unsigned char *)pixels + (size_t)y * info.stride, (size_t)w);
    AndroidBitmap_unlockPixels(env, bitmap);
    if (shelf_x + w + 1 > ATLAS) {
        shelf_x = 0;
        shelf_y += shelf_h + 1;
        shelf_h = 0;
    }
    if (shelf_y + h + 1 > ATLAS) {
        reset_atlas();
        return glyph(px, widx, cp);
    }
    g->x = (unsigned short)shelf_x;
    g->y = (unsigned short)shelf_y;
    g->w = (unsigned short)w;
    g->h = (unsigned short)h;
    shelf_x += w + 1;
    if (h > shelf_h) shelf_h = h;
    glBindTexture(GL_TEXTURE_2D, atlas);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, g->x, g->y, w, h, GL_ALPHA, GL_UNSIGNED_BYTE, scratch);
    glBindTexture(GL_TEXTURE_2D, 0);
    return g;
}

int utf8_next(const char *s, int length, int *index) {
    int i = *index;
    if (i >= length) return -1;
    unsigned char c = (unsigned char)s[i];
    uint32_t cp;
    int n;
    if (c < 0x80) { cp = c; n = 1; }
    else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; }
    else { *index = i + 1; return 0xFFFD; }
    if (i + n > length) { *index = length; return 0xFFFD; }
    for (int k = 1; k < n; ++k) {
        unsigned char cc = (unsigned char)s[i + k];
        if ((cc & 0xC0) != 0x80) { *index = i + 1; return 0xFFFD; }
        cp = (cp << 6) | (cc & 0x3F);
    }
    *index = i + n;
    return (int)cp;
}

int utf8_prev(const char *s, int index) {
    if (index <= 0) return 0;
    index--;
    while (index > 0 && ((unsigned char)s[index] & 0xC0) == 0x80) index--;
    return index;
}

float font_ascent(Font f) {
    const Metrics *m = get_metrics(size_px(f), weight_index(f.weight));
    return m->ascent / gfx_dp();
}

float font_line_height(Font f) {
    const Metrics *m = get_metrics(size_px(f), weight_index(f.weight));
    return (m->ascent + m->descent) / gfx_dp();
}

float font_width(Font f, const char *text, int length) {
    if (!text) return 0;
    if (length < 0) length = (int)strlen(text);
    int px = size_px(f), widx = weight_index(f.weight);
    float track = f.tracking * px, w = 0;
    int i = 0, cp, count = 0;
    while ((cp = utf8_next(text, length, &i)) >= 0) {
        if (cp == '\n' || cp == 1 || cp == 2) continue;
        Glyph *g = glyph(px, widx, (uint32_t)cp);
        w += (g ? g->advance : px * 0.5f) + track;
        count++;
    }
    if (count) w -= track;
    return w / gfx_dp();
}

static Color sample_stops(const Color *stops, int count, float t) {
    if (count == 1) return stops[0];
    t = t - floorf(t);
    float pos = t * (count - 1);
    int i = (int)pos;
    if (i >= count - 1) return stops[count - 1];
    return col_mix(stops[i], stops[i + 1], pos - i);
}

static float draw_impl(Font f, float x, float y, const char *text, int length, Color color,
                       const Color *stops, int stop_count, float gx0, float gx1, float phase) {
    if (!text) return x;
    if (length < 0) length = (int)strlen(text);
    const float dp = gfx_dp();
    int px = size_px(f), widx = weight_index(f.weight);
    const Metrics *m = get_metrics(px, widx);
    float pen = x * dp;
    float baseline = roundf(y * dp) + m->ascent;
    float track = f.tracking * px;
    int i = 0, cp;
    while ((cp = utf8_next(text, length, &i)) >= 0) {
        if (cp == '\n' || cp == 1 || cp == 2) continue;
        Glyph *g = glyph(px, widx, (uint32_t)cp);
        if (!g) continue;
        if (g->w) {
            float x0 = roundf(pen) - PAD, y0 = baseline - PAD - m->ascent;
            float x1 = x0 + g->w, y1 = y0 + g->h;
            Color left = color, right = color;
            if (stops) {
                float span = (gx1 - gx0) * dp;
                if (span < 1) span = 1;
                left = sample_stops(stops, stop_count, (x0 - gx0 * dp) / span + phase);
                right = sample_stops(stops, stop_count, (x1 - gx0 * dp) / span + phase);
            }
            gfx_glyph_px(atlas, x0, y0, x1, y1, (float)g->x / ATLAS, (float)g->y / ATLAS,
                         (float)(g->x + g->w) / ATLAS, (float)(g->y + g->h) / ATLAS, left, right);
        }
        pen += g->advance + track;
    }
    return pen / dp;
}

float font_draw(Font f, float x, float y, const char *text, int length, Color color) {
    return draw_impl(f, x, y, text, length, color, NULL, 0, 0, 0, 0);
}

float font_draw_gradient(Font f, float x, float y, const char *text, int length,
                         const Color *stops, int stop_count, float gx0, float gx1, float phase) {
    return draw_impl(f, x, y, text, length, stops[0], stops, stop_count, gx0, gx1, phase);
}

/* ---------- a capo ---------- */

typedef struct { int span; int start; int end; float width; } Seg;
#define MAX_SEGS 160

static void emit_line(const TextSpan *spans, const Seg *segs, int n, float x, float y, float max_width,
                      float line_height, int align, float line_width) {
    if (n == 0) return;
    Font first = spans[segs[0].span].font;
    float base_asc = font_ascent(first);
    float top = y + (line_height - font_line_height(first)) * 0.5f;
    float baseline = top + base_asc;
    float cx = x;
    if (align == ALIGN_CENTER) cx += (max_width - line_width) * 0.5f;
    else if (align == ALIGN_RIGHT) cx += max_width - line_width;
    for (int i = 0; i < n; ++i) {
        const TextSpan *sp = &spans[segs[i].span];
        float sy = baseline - font_ascent(sp->font);
        font_draw(sp->font, cx, sy, sp->text + segs[i].start, segs[i].end - segs[i].start, sp->color);
        cx += segs[i].width;
    }
}

float text_flow(const TextSpan *spans, int count, float x, float y, float max_width, float line_height,
                int align, int draw) {
    Seg segs[MAX_SEGS];
    int nseg = 0, lines = 0;
    float line_w = 0;
    int pending_span = -1, pending_start = 0, pending_end = 0;
    float pending_w = 0;
    int line_has_content = 0;
    int hard_start = 1;   /* inizio di una riga vera (dopo \n): gli spazi qui sono rientro */
#define FLUSH_LINE() do { \
        if (draw) emit_line(spans, segs, nseg, x, y + lines * line_height, max_width, line_height, align, line_w); \
        lines++; nseg = 0; line_w = 0; pending_span = -1; pending_w = 0; line_has_content = 0; \
    } while (0)
    for (int s = 0; s < count; ++s) {
        const char *t = spans[s].text;
        int len = spans[s].length < 0 ? (int)strlen(t) : spans[s].length;
        int i = 0;
        while (i < len) {
            char c = t[i];
            if (c == 1 || c == 2) { i++; continue; }
            if (c == '\n') {
                FLUSH_LINE();
                hard_start = 1;
                i++;
                continue;
            }
            if (c == ' ' || c == '\t') {
                int j = i;
                while (j < len && (t[j] == ' ' || t[j] == '\t')) j++;
                if (!line_has_content && hard_start && c == ' ') {
                    int k = i;
                    while (k < j && t[k] == ' ') k++;
                    float w = font_width(spans[s].font, t + i, k - i);
                    if (w < max_width * 0.6f && nseg < MAX_SEGS) {
                        segs[nseg++] = (Seg){s, i, k, w};
                        line_w += w;
                    }
                    hard_start = 0;
                    i = j;
                    continue;
                }
                if (line_has_content) {
                    pending_span = s;
                    pending_start = i;
                    pending_end = i + 1;
                    pending_w = font_width(spans[s].font, " ", 1);
                }
                i = j;
                continue;
            }
            hard_start = 0;
            int j = i;
            while (j < len && t[j] != ' ' && t[j] != '\t' && t[j] != '\n' && t[j] != 1 && t[j] != 2) j++;
            float w = font_width(spans[s].font, t + i, j - i);
            float extra = pending_span >= 0 ? pending_w : 0;
            if (line_has_content && line_w + extra + w > max_width + 0.5f) {
                FLUSH_LINE();
                extra = 0;
            }
            if (!line_has_content && w > max_width) {
                /* parola troppo lunga: spezza per caratteri */
                int k = i;
                while (k < j) {
                    int start = k, cut = k;
                    float acc = 0;
                    while (cut < j) {
                        int next = cut;
                        utf8_next(t, j, &next);
                        float cw = font_width(spans[s].font, t + cut, next - cut);
                        if (acc + cw > max_width && cut > start) break;
                        acc += cw;
                        cut = next;
                    }
                    if (nseg < MAX_SEGS) segs[nseg++] = (Seg){s, start, cut, acc};
                    line_w = acc;
                    line_has_content = 1;
                    k = cut;
                    if (k < j) FLUSH_LINE();
                }
                i = j;
                continue;
            }
            if (pending_span >= 0 && line_has_content && nseg < MAX_SEGS) {
                segs[nseg++] = (Seg){pending_span, pending_start, pending_end, pending_w};
                line_w += pending_w;
            }
            pending_span = -1;
            if (nseg < MAX_SEGS) segs[nseg++] = (Seg){s, i, j, w};
            line_w += w;
            line_has_content = 1;
            i = j;
        }
    }
    if (line_has_content || nseg) FLUSH_LINE();
#undef FLUSH_LINE
    return lines * line_height;
}

float text_wrap(Font f, const char *text, float x, float y, float max_width, float line_height,
                Color color, int align, int draw) {
    TextSpan span = {text, -1, f, color};
    return text_flow(&span, 1, x, y, max_width, line_height, align, draw);
}

float text_rich(Font regular, Font bold, const char *text, float x, float y, float max_width,
                float line_height, Color color, Color bold_color, int draw) {
    TextSpan spans[24];
    int n = 0, len = (int)strlen(text), i = 0, start = 0, is_bold = 0;
    while (i <= len && n < 24) {
        if (i == len || text[i] == 1 || text[i] == 2) {
            if (i > start) {
                spans[n].text = text + start;
                spans[n].length = i - start;
                spans[n].font = is_bold ? bold : regular;
                spans[n].color = is_bold ? bold_color : color;
                n++;
            }
            if (i < len) is_bold = text[i] == 1;
            start = i + 1;
        }
        i++;
    }
    return text_flow(spans, n, x, y, max_width, line_height, ALIGN_LEFT, draw);
}
