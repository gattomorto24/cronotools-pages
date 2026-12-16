#include "utilities.h"
#include "media_tools.h"

#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LOG_TAG "CronoToolsC"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define MAX_VERTICES 150000

typedef struct {
    float x;
    float y;
    float r;
    float g;
    float b;
} Vertex;

typedef enum {
    PAGE_HOME,
    PAGE_CATEGORIES,
    PAGE_FAMILIES,
    PAGE_RUNNER,
    PAGE_GUIDE,
    PAGE_TERMS,
    PAGE_MEDIA,
    PAGE_MEDIA_FILES,
    PAGE_MEDIA_RESULT,
    PAGE_VIDEO_TRIM,
    PAGE_QR
} Page;

typedef struct {
    struct android_app *app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    GLuint program;
    GLuint buffer;
    GLint screen_uniform;
    GLint position_attribute;
    GLint color_attribute;
    int width;
    int height;
    float scale_x;
    float scale_y;
    Page page;
    int category;
    int family;
    int variant;
    int scroll;
    char input[512];
    char output[2048];
    float touch_x;
    float touch_y;
    CtMediaFile media_files[CT_MEDIA_LIMIT];
    int media_file_count;
    int media_operation;
    int media_file_index;
    int media_video;
    int qr_ready;
    unsigned char qr_matrix[CT_QR_SIZE][CT_QR_SIZE];
} App;

static Vertex vertices[MAX_VERTICES];
static size_t vertex_count;
static const char *vertex_shader =
    "attribute vec2 a_position;\n"
    "attribute vec3 a_color;\n"
    "uniform vec2 u_screen;\n"
    "varying vec3 v_color;\n"
    "void main() {\n"
    "  vec2 p = vec2(a_position.x / u_screen.x * 2.0 - 1.0, 1.0 - a_position.y / u_screen.y * 2.0);\n"
    "  gl_Position = vec4(p, 0.0, 1.0);\n"
    "  v_color = a_color;\n"
    "}\n";
static const char *fragment_shader =
    "precision mediump float;\n"
    "varying vec3 v_color;\n"
    "void main() { gl_FragColor = vec4(v_color, 1.0); }\n";

static const unsigned char *glyph(char c) {
    static const unsigned char blank[7] = {0, 0, 0, 0, 0, 0, 0};
    static const unsigned char letters[26][7] = {
        {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
        {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
        {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
        {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
        {14, 4, 4, 4, 4, 4, 14}, {7, 2, 2, 2, 18, 18, 12},
        {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
        {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17},
        {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
        {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
        {15, 16, 16, 14, 1, 1, 30}, {31, 4, 4, 4, 4, 4, 4},
        {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},
        {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
        {17, 17, 10, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31}
    };
    static const unsigned char digits[10][7] = {
        {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
        {14, 17, 1, 2, 4, 8, 31}, {30, 1, 1, 14, 1, 1, 30},
        {2, 6, 10, 18, 31, 2, 2}, {31, 16, 16, 30, 1, 1, 30},
        {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
        {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}
    };
    static const unsigned char dash[7] = {0, 0, 0, 31, 0, 0, 0};
    static const unsigned char underscore[7] = {0, 0, 0, 0, 0, 0, 31};
    static const unsigned char period[7] = {0, 0, 0, 0, 0, 12, 12};
    static const unsigned char colon[7] = {0, 12, 12, 0, 12, 12, 0};
    static const unsigned char question[7] = {14, 17, 1, 2, 4, 0, 4};
    static const unsigned char slash[7] = {1, 2, 2, 4, 8, 8, 16};
    static const unsigned char plus[7] = {0, 4, 4, 31, 4, 4, 0};
    static const unsigned char apostrophe[7] = {12, 12, 8, 0, 0, 0, 0};
    static const unsigned char equal[7] = {0, 31, 0, 31, 0, 0, 0};
    static const unsigned char left_paren[7] = {2, 4, 8, 8, 8, 4, 2};
    static const unsigned char right_paren[7] = {8, 4, 2, 2, 2, 4, 8};
    static const unsigned char greater[7] = {16, 8, 4, 2, 4, 8, 16};
    static const unsigned char less[7] = {1, 2, 4, 8, 4, 2, 1};
    static const unsigned char bang[7] = {4, 4, 4, 4, 4, 0, 4};
    static const unsigned char comma[7] = {0, 0, 0, 0, 4, 4, 8};
    static const unsigned char hash[7] = {10, 10, 31, 10, 31, 10, 10};
    static const unsigned char left_brace[7] = {3, 4, 4, 8, 4, 4, 3};
    static const unsigned char right_brace[7] = {24, 4, 4, 2, 4, 4, 24};
    static const unsigned char left_bracket[7] = {14, 8, 8, 8, 8, 8, 14};
    static const unsigned char right_bracket[7] = {14, 2, 2, 2, 2, 2, 14};
    static const unsigned char percent[7] = {24, 25, 2, 4, 8, 19, 3};
    static const unsigned char quote[7] = {10, 10, 10, 0, 0, 0, 0};
    static const unsigned char star[7] = {0, 4, 21, 14, 21, 4, 0};
    static const unsigned char ampersand[7] = {12, 18, 20, 8, 21, 18, 13};
    static const unsigned char at[7] = {14, 17, 1, 13, 21, 21, 14};
    static const unsigned char semicolon[7] = {0, 12, 12, 0, 12, 4, 8};
    static const unsigned char pipe[7] = {4, 4, 4, 4, 4, 4, 4};
    static const unsigned char dollar[7] = {4, 15, 20, 14, 5, 30, 4};
    static const unsigned char backslash[7] = {16, 8, 8, 4, 2, 2, 1};
    static const unsigned char caret[7] = {4, 10, 17, 0, 0, 0, 0};
    static const unsigned char tilde[7] = {0, 0, 8, 21, 2, 0, 0};

    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c >= '0' && c <= '9') return digits[c - '0'];
    switch (c) {
        case '-': return dash;
        case '_': return underscore;
        case '.': return period;
        case ':': return colon;
        case '?': return question;
        case '/': return slash;
        case '+': return plus;
        case '\'': return apostrophe;
        case '=': return equal;
        case '(': return left_paren;
        case ')': return right_paren;
        case '>': return greater;
        case '<': return less;
        case '!': return bang;
        case ',': return comma;
        case '#': return hash;
        case '{': return left_brace;
        case '}': return right_brace;
        case '[': return left_bracket;
        case ']': return right_bracket;
        case '%': return percent;
        case '"': return quote;
        case '*': return star;
        case '&': return ampersand;
        case '@': return at;
        case ';': return semicolon;
        case '|': return pipe;
        case '$': return dollar;
        case '\\': return backslash;
        case '^': return caret;
        case '~': return tilde;
        default: return blank;
    }
}

static void add_rect(float x, float y, float w, float h, float r, float g, float b) {
    if (vertex_count + 6 > MAX_VERTICES) return;
    const Vertex quad[6] = {
        {x, y, r, g, b}, {x + w, y, r, g, b}, {x + w, y + h, r, g, b},
        {x, y, r, g, b}, {x + w, y + h, r, g, b}, {x, y + h, r, g, b}
    };
    memcpy(&vertices[vertex_count], quad, sizeof(quad));
    vertex_count += 6;
}

static void add_text(const char *text, float x, float y, float pixel, float r, float g, float b, size_t max_chars) {
    if (text == NULL) return;
    size_t count = 0;
    for (const char *p = text; *p && count < max_chars; ++p, ++count) {
        if (*p == '\n') break;
        const unsigned char *rows = glyph(*p);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (rows[row] & (1u << (4 - col))) {
                    add_rect(x + (float)col * pixel, y + (float)row * pixel, pixel, pixel, r, g, b);
                }
            }
        }
        x += pixel * 6.0f;
    }
}

static void add_wrapped(const char *text, float x, float y, float pixel, float max_width, float line_height,
                        float r, float g, float b, int max_lines) {
    if (text == NULL) return;
    const int max_chars = (int)(max_width / (pixel * 6.0f));
    if (max_chars < 1) return;
    char line[160];
    int line_count = 0;
    while (*text && line_count < max_lines) {
        size_t used = 0;
        while (*text && *text != '\n' && used < (size_t)max_chars && used < sizeof(line) - 1) {
            line[used++] = *text++;
        }
        if (*text && *text != '\n' && used == (size_t)max_chars) {
            size_t split = used;
            while (split > 0 && line[split - 1] != ' ') split--;
            if (split > 0) {
                text -= used - split;
                used = split - 1;
            }
        }
        if (*text == '\n') text++;
        line[used] = '\0';
        while (used > 0 && line[used - 1] == ' ') line[--used] = '\0';
        add_text(line, x, y + line_count * line_height, pixel, r, g, b, sizeof(line));
        line_count++;
    }
}

static GLuint compile_shader(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint okay = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &okay);
    if (!okay) {
        char message[512];
        glGetShaderInfoLog(shader, sizeof(message), NULL, message);
        LOGE("shader compile failed: %s", message);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

/* Il disegno usa uno spazio logico 360x800 stirato su tutta la finestra:
 * il tocco va riportato nello stesso spazio, asse per asse. */
static void update_scale(App *app) {
    app->scale_x = app->width > 0 ? (float)app->width / 360.0f : 1.0f;
    app->scale_y = app->height > 0 ? (float)app->height / 800.0f : 1.0f;
}

static int init_egl(App *app) {
    const EGLint config_attrs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    const EGLint context_attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLint config_count;
    EGLConfig config;
    app->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (app->display == EGL_NO_DISPLAY || !eglInitialize(app->display, NULL, NULL)) return 0;
    if (!eglChooseConfig(app->display, config_attrs, &config, 1, &config_count) || config_count == 0) return 0;
    app->context = eglCreateContext(app->display, config, EGL_NO_CONTEXT, context_attrs);
    app->surface = eglCreateWindowSurface(app->display, config, app->app->window, NULL);
    if (app->context == EGL_NO_CONTEXT || app->surface == EGL_NO_SURFACE) return 0;
    if (!eglMakeCurrent(app->display, app->surface, app->surface, app->context)) return 0;

    GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_shader);
    GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_shader);
    if (!vertex || !fragment) return 0;
    app->program = glCreateProgram();
    glAttachShader(app->program, vertex);
    glAttachShader(app->program, fragment);
    glLinkProgram(app->program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = GL_FALSE;
    glGetProgramiv(app->program, GL_LINK_STATUS, &linked);
    if (!linked) return 0;
    app->position_attribute = glGetAttribLocation(app->program, "a_position");
    app->color_attribute = glGetAttribLocation(app->program, "a_color");
    app->screen_uniform = glGetUniformLocation(app->program, "u_screen");
    glGenBuffers(1, &app->buffer);
    app->width = ANativeWindow_getWidth(app->app->window);
    app->height = ANativeWindow_getHeight(app->app->window);
    update_scale(app);
    return 1;
}

static void destroy_egl(App *app) {
    if (app->display != EGL_NO_DISPLAY) {
        eglMakeCurrent(app->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (app->context != EGL_NO_CONTEXT) eglDestroyContext(app->display, app->context);
        if (app->surface != EGL_NO_SURFACE) eglDestroySurface(app->display, app->surface);
        eglTerminate(app->display);
    }
    app->display = EGL_NO_DISPLAY;
    app->context = EGL_NO_CONTEXT;
    app->surface = EGL_NO_SURFACE;
}

static void add_button(float y, const char *text, int accent) {
    const float x = 20.0f, width = 320.0f, height = 58.0f;
    if (accent) add_rect(x, y, width, height, .23f, .43f, .31f);
    else add_rect(x, y, width, height, .12f, .17f, .14f);
    add_text(text, x + 17, y + 22, 1.7f, .93f, .95f, .88f, 35);
}

static void add_top_bar(App *app, const char *title) {
    add_rect(0, 0, 360, 66, .09f, .13f, .10f);
    if (app->page != PAGE_HOME) add_text("<", 20, 28, 2.2f, .86f, .91f, .80f, 3);
    add_text(title, app->page == PAGE_HOME ? 22 : 52, 25, 2.1f, .95f, .96f, .90f, 35);
}

static void add_bottom_bar(void) {
    add_rect(0, 730, 360, 70, .08f, .11f, .09f);
    add_text("HOME", 27, 756, 1.25f, .70f, .78f, .67f, 12);
    add_text("TOOLS", 142, 756, 1.25f, .70f, .78f, .67f, 12);
    add_text("GUIDE", 266, 756, 1.25f, .70f, .78f, .67f, 12);
}

static const char *const keyboard_rows[5] = {
    "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", "#{}[],.:/%+-="
};

static void draw_keyboard(float start_y) {
    for (int row = 0; row < 5; ++row) {
        float y = start_y + row * 41.0f;
        const char *line = keyboard_rows[row];
        int count = (int)strlen(line);
        float cell = 328.0f / (float)count;
        for (int key = 0; key < count; ++key) {
            float x = 16.0f + key * cell;
            add_rect(x + 1.0f, y, cell - 2.0f, 36, .11f, .15f, .12f);
            char label[2] = {line[key], '\0'};
            const float pixel = 1.6f;
            add_text(label, x + (cell - 5.0f * pixel) / 2.0f, y + (36.0f - 7.0f * pixel) / 2.0f,
                     pixel, .90f, .92f, .85f, 1);
        }
    }
    float actions_y = start_y + 207.0f;
    add_rect(16, actions_y, 102, 39, .11f, .15f, .12f);
    add_rect(129, actions_y, 102, 39, .11f, .15f, .12f);
    add_rect(242, actions_y, 102, 39, .11f, .15f, .12f);
    add_text("SPAZIO", 24, actions_y + 15, 1.1f, .90f, .92f, .85f, 14);
    add_text("INVIO", 157, actions_y + 15, 1.1f, .90f, .92f, .85f, 14);
    add_text("CANCELLA", 248, actions_y + 15, 1.0f, .90f, .92f, .85f, 16);
}

static void draw_home(App *app) {
    add_top_bar(app, "CRONOTOOLS C");
    add_text("TOOLS, REIMAGINED", 22, 92, 1.25f, .58f, .74f, .55f, 40);
    add_text("TUTTO IN", 22, 126, 3.2f, .96f, .97f, .91f, 22);
    add_text("UN POSTO.", 22, 157, 3.2f, .96f, .97f, .91f, 22);
    add_wrapped("Una suite nativa Android, elaborata direttamente sul dispositivo.", 22, 204, 1.55f, 315, 15, .70f, .77f, .68f, 3);
    add_button(270, "ESPLORA LE CATEGORIE", 1);
    add_button(340, "STRUMENTI IMMAGINE E VIDEO", 0);
    add_button(410, "GUIDA ALLA MOTOZAPPA", 0);
    add_button(480, "TERMINI E PRIVACY", 0);
    add_rect(20, 566, 320, 86, .14f, .20f, .15f);
    add_text("PRIVATO PER PROGETTO", 36, 584, 1.3f, .77f, .85f, .70f, 40);
    add_wrapped("Le nuove funzioni vengono eseguite nel dispositivo. File e risultati non sono inviati a CronoTools.", 36, 606, 1.3f, 285, 13, .70f, .77f, .68f, 3);
    add_bottom_bar();
}

static void draw_categories(App *app) {
    add_top_bar(app, "CATEGORIE");
    add_text("SCEGLI UN AMBITO", 22, 88, 1.35f, .61f, .75f, .58f, 40);
    for (int i = 0; i < ct_category_count(); ++i) {
        float y = 124.0f + i * 55.0f - app->scroll;
        if (y < 70 || y > 720) continue;
        add_rect(18, y, 324, 47, .12f, .17f, .14f);
        add_text(ct_category_name(i), 32, y + 19, 1.55f, .93f, .95f, .88f, 35);
        add_text(">", 317, y + 18, 1.5f, .58f, .74f, .55f, 2);
    }
    add_bottom_bar();
}

static void draw_families(App *app) {
    const char *category = ct_category_name(app->category);
    add_top_bar(app, category ? category : "STRUMENTI");
    const int count = ct_family_count(app->category);
    for (int i = 0; i < count; ++i) {
        const CtFamily *family = ct_family_at(app->category, i);
        float y = 94.0f + i * 84.0f - app->scroll;
        if (!family || y < 70 || y > 720) continue;
        add_rect(18, y, 324, 72, .12f, .17f, .14f);
        add_text(family->name, 32, y + 17, 1.6f, .94f, .95f, .89f, 35);
        int variants = ct_tool_count(app->category, i);
        char detail[48];
        snprintf(detail, sizeof(detail), "%d VARIANTI", variants);
        add_text(detail, 32, y + 43, 1.1f, .61f, .75f, .58f, 30);
        add_text(">", 317, y + 30, 1.5f, .58f, .74f, .55f, 2);
    }
    add_bottom_bar();
}

static void draw_runner(App *app) {
    const int count = ct_tool_count(app->category, app->family);
    const CtTool *tool = ct_tool_at(app->category, app->family, app->variant);
    add_top_bar(app, "STRUMENTO");
    add_text(tool ? tool->name : "VARIANTE", 20, 87, 1.65f, .93f, .95f, .88f, 42);
    char variant_label[48];
    snprintf(variant_label, sizeof(variant_label), "%d / %d", app->variant + 1, count);
    add_rect(18, 106, 100, 30, .12f, .17f, .14f);
    add_rect(242, 106, 100, 30, .12f, .17f, .14f);
    add_text("< PREC", 38, 114, 1.3f, .80f, .88f, .76f, 8);
    add_text("SUCC >", 262, 114, 1.3f, .80f, .88f, .76f, 8);
    add_text(variant_label, 180.0f - (float)strlen(variant_label) * 1.3f * 3.0f, 114, 1.3f, .62f, .76f, .60f, 30);
    add_text("INPUT", 20, 147, 1.15f, .64f, .76f, .62f, 15);
    add_rect(18, 163, 324, 94, .12f, .17f, .14f);
    add_wrapped(app->input, 30, 179, 1.5f, 300, 14, .94f, .95f, .89f, 5);
    add_text("RISULTATO", 20, 277, 1.15f, .64f, .76f, .62f, 18);
    add_rect(18, 293, 324, 82, .10f, .14f, .11f);
    add_wrapped(app->output, 30, 308, 1.35f, 300, 13, .83f, .89f, .80f, 5);
    add_rect(18, 389, 324, 48, .25f, .46f, .31f);
    add_text("ESEGUI VARIANTE", 90, 408, 1.55f, .98f, .98f, .94f, 28);
    draw_keyboard(447);
    add_bottom_bar();
}

static const char *article_line(const char *text, int line, char *buffer, size_t size) {
    const char *start = text;
    for (int i = 0; i < line; ++i) {
        start = strchr(start, '\n');
        if (!start) return NULL;
        start++;
    }
    const char *end = strchr(start, '\n');
    size_t length = end ? (size_t)(end - start) : strlen(start);
    if (length >= size) length = size - 1;
    memcpy(buffer, start, length);
    buffer[length] = '\0';
    return buffer;
}

static void draw_article(App *app, const char *title, const char *text) {
    add_top_bar(app, title);
    char line[220];
    for (int i = 0; i < 32; ++i) {
        const char *value = article_line(text, app->scroll + i, line, sizeof(line));
        if (!value) break;
        add_wrapped(value, 20, 88 + i * 18, 1.25f, 320, 13, .86f, .90f, .82f, 2);
    }
    add_bottom_bar();
}

static void draw_media(App *app) {
    add_top_bar(app, "IMMAGINI E VIDEO");
    add_text("STRUMENTI MULTIMEDIALI", 20, 91, 1.3f, .62f, .76f, .60f, 42);
    if (app->output[0]) add_wrapped(app->output, 20, 111, 1.0f, 320, 11, .97f, .72f, .42f, 2);
    const char *items[] = {
        "CONVERTI IMMAGINI", "RIDIMENSIONA", "RITAGLIA", "RUOTA", "SPECCHIA",
        "FILTRI", "COLORA", "TAGLIA VIDEO", "QR CODE"
    };
    for (int i = 0; i < 9; ++i) {
        float y = 143.0f + i * 58.0f - app->scroll;
        if (y < 70 || y > 720) continue;
        add_rect(18, y, 324, 49, .12f, .17f, .14f);
        add_text(items[i], 32, y + 19, 1.4f, .93f, .95f, .88f, 36);
    }
    add_bottom_bar();
}

static void draw_media_files(App *app) {
    add_top_bar(app, app->media_video ? "SCEGLI VIDEO" : "SCEGLI FOTO");
    add_text("FILE LOCALI DEL DISPOSITIVO", 20, 88, 1.2f, .62f, .76f, .60f, 42);
    for (int i = 0; i < app->media_file_count; ++i) {
        float y = 120.0f + i * 58.0f - app->scroll;
        if (y < 70 || y > 720) continue;
        add_rect(18, y, 324, 49, .12f, .17f, .14f);
        add_text(app->media_files[i].name, 30, y + 11, 1.0f, .93f, .95f, .88f, 44);
        char size[48];
        snprintf(size, sizeof(size), "%llu KB", app->media_files[i].bytes / 1024);
        add_text(size, 30, y + 31, 1.0f, .61f, .75f, .58f, 20);
    }
    add_bottom_bar();
}

static void draw_media_result(App *app) {
    add_top_bar(app, "RISULTATO MEDIA");
    add_wrapped(app->output, 22, 100, 1.35f, 316, 16, .90f, .94f, .86f, 30);
    add_bottom_bar();
}

static void draw_video_trim(App *app) {
    add_top_bar(app, "TAGLIA VIDEO");
    add_wrapped(app->media_files[app->media_file_index].name,
                20, 88, 1.15f, 320, 13, .80f, .88f, .78f, 2);
    add_text("INIZIO E FINE IN SECONDI", 20, 122, 1.0f, .62f, .76f, .60f, 38);
    add_rect(18, 139, 324, 70, .12f, .17f, .14f);
    add_wrapped(app->input, 30, 153, 1.4f, 300, 14, .94f, .95f, .89f, 3);
    add_text("APPROSSIMATO AL FOTOGRAMMA CHIAVE", 20, 218, .9f, .72f, .77f, .68f, 42);
    add_rect(18, 252, 324, 48, .25f, .46f, .31f);
    add_text("TAGLIA E SALVA MP4", 83, 271, 1.4f, .98f, .98f, .94f, 30);
    draw_keyboard(335);
    add_bottom_bar();
}

static void draw_qr(App *app) {
    add_top_bar(app, "GENERA QR");
    add_text("TESTO ASCII (MASSIMO 17)", 20, 88, 1.1f, .62f, .76f, .60f, 40);
    add_rect(18, 106, 324, 54, .12f, .17f, .14f);
    add_wrapped(app->input, 28, 122, 1.25f, 300, 14, .94f, .95f, .89f, 2);
    if (app->qr_ready) {
        float module = 5.5f, left = (360.0f - (CT_QR_SIZE + 8) * module) / 2.0f, top = 172.0f;
        add_rect(left, top, (CT_QR_SIZE + 8) * module, (CT_QR_SIZE + 8) * module, 1, 1, 1);
        for (int row = 0; row < CT_QR_SIZE; ++row)
            for (int col = 0; col < CT_QR_SIZE; ++col)
                if (app->qr_matrix[row][col])
                    add_rect(left + (col + 4) * module, top + (row + 4) * module, module, module, 0, 0, 0);
    }
    add_rect(18, 389, 324, 48, .25f, .46f, .31f);
    add_text("GENERA E SALVA QR PNG", 65, 408, 1.3f, .98f, .98f, .94f, 36);
    if (app->output[0]) add_wrapped(app->output, 20, 333, .85f, 320, 9, .95f, .82f, .52f, 5);
    draw_keyboard(447);
    add_bottom_bar();
}

static void render(App *app) {
    if (app->display == EGL_NO_DISPLAY || app->surface == EGL_NO_SURFACE) return;
    if (!eglMakeCurrent(app->display, app->surface, app->surface, app->context)) return;
    EGLint surface_width = 0, surface_height = 0;
    if (eglQuerySurface(app->display, app->surface, EGL_WIDTH, &surface_width) &&
        eglQuerySurface(app->display, app->surface, EGL_HEIGHT, &surface_height) &&
        surface_width > 0 && surface_height > 0 &&
        (surface_width != app->width || surface_height != app->height)) {
        app->width = surface_width;
        app->height = surface_height;
        update_scale(app);
    }
    glViewport(0, 0, app->width, app->height);
    glClearColor(.055f, .075f, .060f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    vertex_count = 0;
    if (app->page == PAGE_HOME) draw_home(app);
    else if (app->page == PAGE_CATEGORIES) draw_categories(app);
    else if (app->page == PAGE_FAMILIES) draw_families(app);
    else if (app->page == PAGE_RUNNER) draw_runner(app);
    else if (app->page == PAGE_GUIDE) draw_article(app, "MOTOZAPPA", ct_guide_text());
    else if (app->page == PAGE_TERMS) draw_article(app, "TERMINI", ct_terms_text());
    else if (app->page == PAGE_MEDIA) draw_media(app);
    else if (app->page == PAGE_MEDIA_FILES) draw_media_files(app);
    else if (app->page == PAGE_MEDIA_RESULT) draw_media_result(app);
    else if (app->page == PAGE_VIDEO_TRIM) draw_video_trim(app);
    else if (app->page == PAGE_QR) draw_qr(app);
    glUseProgram(app->program);
    glBindBuffer(GL_ARRAY_BUFFER, app->buffer);
    glBufferData(GL_ARRAY_BUFFER, vertex_count * sizeof(Vertex), vertices, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray((GLuint)app->position_attribute);
    glEnableVertexAttribArray((GLuint)app->color_attribute);
    glVertexAttribPointer((GLuint)app->position_attribute, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)0);
    glVertexAttribPointer((GLuint)app->color_attribute, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)(2 * sizeof(float)));
    glUniform2f(app->screen_uniform, 360.0f, 800.0f);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertex_count);
    eglSwapBuffers(app->display, app->surface);
}

static void append_input(App *app, const char *text) {
    size_t current = strlen(app->input);
    size_t extra = strlen(text);
    if (current + extra < sizeof(app->input) - 1) strcat(app->input, text);
}

static void select_category(App *app, int index) {
    if (index < 0 || index >= ct_category_count()) return;
    app->category = index;
    app->family = 0;
    app->scroll = 0;
    app->page = PAGE_FAMILIES;
}

static void on_touch(App *app, float x, float y) {
    x /= app->scale_x;
    y /= app->scale_y;
    if (y >= 730) {
        if (x < 120) app->page = PAGE_HOME;
        else if (x < 240) { app->page = PAGE_CATEGORIES; app->scroll = 0; }
        else { app->page = PAGE_GUIDE; app->scroll = 0; }
        return;
    }
    if (app->page == PAGE_HOME) {
        if (y >= 260 && y < 330) { app->page = PAGE_CATEGORIES; app->scroll = 0; }
        else if (y >= 335 && y < 405) { app->page = PAGE_MEDIA; app->scroll = 0; }
        else if (y >= 405 && y < 475) { app->page = PAGE_GUIDE; app->scroll = 0; }
        else if (y >= 475 && y < 545) { app->page = PAGE_TERMS; app->scroll = 0; }
        return;
    }
    if (y < 66 && app->page != PAGE_HOME) {
        if (app->page == PAGE_MEDIA_FILES || app->page == PAGE_MEDIA_RESULT ||
            app->page == PAGE_VIDEO_TRIM || app->page == PAGE_QR) {
            app->page = PAGE_MEDIA;
            app->scroll = 0;
        } else app->page = PAGE_HOME;
        app->scroll = 0;
        return;
    }
    if (app->page == PAGE_CATEGORIES) {
        int index = (int)((y - 124 + app->scroll) / 55.0f);
        select_category(app, index);
        return;
    }
    if (app->page == PAGE_FAMILIES) {
        int index = (int)((y - 94 + app->scroll) / 84.0f);
        if (index >= 0 && index < ct_family_count(app->category)) {
            app->family = index;
            app->variant = 0;
            app->input[0] = '\0';
            app->output[0] = '\0';
            app->page = PAGE_RUNNER;
        }
        return;
    }
    if (app->page == PAGE_RUNNER) {
        if (y >= 105 && y < 140) {
            int count = ct_tool_count(app->category, app->family);
            if (x < 120 && count > 0) app->variant = (app->variant + count - 1) % count;
            else if (x > 230 && count > 0) app->variant = (app->variant + 1) % count;
        } else if (y >= 389 && y < 437) {
            if (!ct_execute(app->category, app->family, app->variant, app->input, app->output, sizeof(app->output))) {
                if (app->output[0] == '\0') snprintf(app->output, sizeof(app->output), "Operazione non riuscita.");
            }
        } else if (y >= 447 && y < 652) {
            int row = (int)((y - 447) / 41.0f);
            if (row < 0 || row > 4) return;
            const char *line = keyboard_rows[row];
            int count = (int)strlen(line);
            int key = (int)((x - 16) / (328.0f / count));
            if (key >= 0 && key < count) {
                char value[2] = {line[key], '\0'};
                append_input(app, value);
            }
        } else if (y >= 654 && y < 700) {
            if (x < 120) append_input(app, " ");
            else if (x < 240) append_input(app, "\n");
            else if (strlen(app->input) > 0) app->input[strlen(app->input) - 1] = '\0';
        }
        return;
    }
    if (app->page == PAGE_MEDIA) {
        int index = (int)((y - 143 + app->scroll) / 58.0f);
        if (index < 0 || index >= 9) return;
        app->output[0] = '\0';
        app->scroll = 0;
        if (index == 8) {
            app->input[0] = '\0';
            strcpy(app->input, "CRONOTOOLS");
            app->qr_ready = 0;
            app->page = PAGE_QR;
            return;
        }
        app->media_video = index == 7;
        app->media_operation = index;
        app->media_file_count = ct_media_scan(app->media_video, app->media_files,
                                               CT_MEDIA_LIMIT, app->output, sizeof(app->output));
        if (app->media_file_count > 0) {
            app->page = PAGE_MEDIA_FILES;
        }
        return;
    }
    if (app->page == PAGE_MEDIA_FILES) {
        int index = (int)((y - 120 + app->scroll) / 58.0f);
        if (index < 0 || index >= app->media_file_count) return;
        app->media_file_index = index;
        app->output[0] = '\0';
        if (app->media_video) {
            strcpy(app->input, "0\n10");
            app->page = PAGE_VIDEO_TRIM;
        } else {
            if (!ct_media_process_image(app->media_operation, &app->media_files[index],
                                       app->output, sizeof(app->output)) && app->output[0] == '\0')
                snprintf(app->output, sizeof(app->output), "Elaborazione immagine non riuscita.");
            app->page = PAGE_MEDIA_RESULT;
        }
        return;
    }
    if (app->page == PAGE_VIDEO_TRIM) {
        if (y >= 252 && y < 300) {
            if (!ct_media_trim_video(&app->media_files[app->media_file_index], app->input,
                                     app->output, sizeof(app->output)) && app->output[0] == '\0')
                snprintf(app->output, sizeof(app->output), "Taglio video non riuscito.");
            app->page = PAGE_MEDIA_RESULT;
        } else if (y >= 335 && y < 540) {
            int row = (int)((y - 335) / 41.0f);
            if (row < 0 || row > 4) return;
            const char *line = keyboard_rows[row];
            int count = (int)strlen(line);
            int key = (int)((x - 16) / (328.0f / count));
            if (key >= 0 && key < count) {
                char value[2] = {line[key], '\0'};
                append_input(app, value);
            }
        } else if (y >= 542 && y < 590) {
            if (x < 120) append_input(app, " ");
            else if (x < 240) append_input(app, "\n");
            else if (strlen(app->input) > 0) app->input[strlen(app->input) - 1] = '\0';
        }
        return;
    }
    if (app->page == PAGE_QR) {
        if (y >= 389 && y < 437) {
            app->output[0] = '\0';
            if (ct_media_save_qr(app->input, app->qr_matrix, app->output, sizeof(app->output)))
                app->qr_ready = 1;
            else app->qr_ready = 0;
        } else if (y >= 447 && y < 652) {
            int row = (int)((y - 447) / 41.0f);
            if (row < 0 || row > 4) return;
            const char *line = keyboard_rows[row];
            int count = (int)strlen(line);
            int key = (int)((x - 16) / (328.0f / count));
            if (key >= 0 && key < count) {
                char value[2] = {line[key], '\0'};
                append_input(app, value);
                app->qr_ready = 0;
                app->output[0] = '\0';
            }
        } else if (y >= 654 && y < 700) {
            if (x < 120) append_input(app, " ");
            else if (x < 240) append_input(app, "\n");
            else if (strlen(app->input) > 0) app->input[strlen(app->input) - 1] = '\0';
            app->qr_ready = 0;
            app->output[0] = '\0';
        }
        return;
    }
}

static void scroll_page(App *app, float distance) {
    int amount;
    int maximum = 0;
    if (app->page == PAGE_CATEGORIES) {
        amount = (int)distance;
        maximum = ct_category_count() * 55 - 580;
    } else if (app->page == PAGE_FAMILIES) {
        amount = (int)distance;
        maximum = ct_family_count(app->category) * 84 - 620;
    } else if (app->page == PAGE_MEDIA) {
        amount = (int)distance;
        maximum = 143 + 9 * 58 - 700;
    } else if (app->page == PAGE_MEDIA_FILES) {
        amount = (int)distance;
        maximum = app->media_file_count * 58 - 620;
    } else if (app->page == PAGE_GUIDE || app->page == PAGE_TERMS) {
        const char *text = app->page == PAGE_GUIDE ? ct_guide_text() : ct_terms_text();
        int lines = 1;
        for (const char *p = text; *p; ++p) if (*p == '\n') lines++;
        amount = (int)(distance / 18.0f);
        maximum = lines - 30;
    } else return;
    if (maximum < 0) maximum = 0;
    app->scroll += amount;
    if (app->scroll < 0) app->scroll = 0;
    if (app->scroll > maximum) app->scroll = maximum;
}

static int on_input(struct android_app *android_app, AInputEvent *event) {
    App *app = android_app->userData;
    if (app == NULL || AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) return 0;
    int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    float x = AMotionEvent_getX(event, 0);
    float y = AMotionEvent_getY(event, 0);
    if (action == AMOTION_EVENT_ACTION_DOWN) {
        app->touch_x = x;
        app->touch_y = y;
        return 1;
    }
    if (action == AMOTION_EVENT_ACTION_UP) {
        float delta = (app->touch_y - y) / app->scale_y;
        if (fabsf(delta) > 28.0f) scroll_page(app, delta);
        else on_touch(app, x, y);
        return 1;
    }
    return 1;
}

static void on_command(struct android_app *android_app, int32_t command) {
    App *app = android_app->userData;
    if (app == NULL) return;
    switch (command) {
        case APP_CMD_INIT_WINDOW:
            if (android_app->window != NULL) {
                if (init_egl(app)) render(app);
                else {
                    LOGE("EGL initialization failed: 0x%x", eglGetError());
                    destroy_egl(app);
                }
            }
            break;
        case APP_CMD_TERM_WINDOW:
            destroy_egl(app);
            break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONFIG_CHANGED:
            if (android_app->window != NULL) {
                app->width = ANativeWindow_getWidth(android_app->window);
                app->height = ANativeWindow_getHeight(android_app->window);
                update_scale(app);
                render(app);
            }
            break;
        default:
            break;
    }
}

void android_main(struct android_app *android_app) {
    /* Statico: lo stato (con l'elenco dei file) e' grande per lo stack del thread nativo. */
    static App app;
    memset(&app, 0, sizeof(app));
    app.app = android_app;
    app.display = EGL_NO_DISPLAY;
    app.surface = EGL_NO_SURFACE;
    app.context = EGL_NO_CONTEXT;
    app.page = PAGE_HOME;
#ifdef __ANDROID__
    ct_set_java_vm(android_app->activity->vm);
#endif
    ct_media_init(android_app->activity);
    android_app->userData = &app;
    android_app->onAppCmd = on_command;
    android_app->onInputEvent = on_input;
    app.input[0] = '\0';
    app.output[0] = '\0';

    while (!android_app->destroyRequested) {
        int events;
        struct android_poll_source *source;
        int ident;
        while ((ident = ALooper_pollOnce(16, NULL, &events, (void **)&source)) >= 0) {
            if (source != NULL) source->process(android_app, source);
            if (android_app->destroyRequested) break;
        }
        render(&app);
    }
    destroy_egl(&app);
}
