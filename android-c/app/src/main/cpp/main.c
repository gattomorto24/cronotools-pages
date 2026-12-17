/* CronoTools nativo: NativeActivity + OpenGL ES 2. Tutta l'interfaccia è disegnata in C. */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <math.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "font.h"
#include "gfx.h"
#include "platform.h"
#include "ui.h"
#include "updates.h"
#include "utilities.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "CronoTools", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CronoTools", __VA_ARGS__)

typedef struct {
    struct android_app *app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    int width, height;
    int focused, ready;
    float dp;
    double start, last, last_insets;
} Engine;

static Engine engine;

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void gl_teardown(void) {
    if (engine.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(engine.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (engine.context != EGL_NO_CONTEXT) eglDestroyContext(engine.display, engine.context);
        if (engine.surface != EGL_NO_SURFACE) eglDestroySurface(engine.display, engine.surface);
        eglTerminate(engine.display);
    }
    engine.display = EGL_NO_DISPLAY;
    engine.surface = EGL_NO_SURFACE;
    engine.context = EGL_NO_CONTEXT;
    if (engine.ready) {
        gallery_close();
        tools_gl_lost();
        font_release();
        gfx_release();
    }
    engine.ready = 0;
}

static int gl_setup(void) {
    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 0, EGL_NONE,
    };
    const EGLint context_attribs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    engine.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (engine.display == EGL_NO_DISPLAY || !eglInitialize(engine.display, NULL, NULL)) {
        LOGE("eglInitialize non riuscito");
        engine.display = EGL_NO_DISPLAY;
        return 0;
    }
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig(engine.display, attribs, &config, 1, &count) || count < 1) {
        LOGE("nessuna configurazione EGL");
        gl_teardown();
        return 0;
    }
    engine.surface = eglCreateWindowSurface(engine.display, config, engine.app->window, NULL);
    engine.context = eglCreateContext(engine.display, config, EGL_NO_CONTEXT, context_attribs);
    if (engine.surface == EGL_NO_SURFACE || engine.context == EGL_NO_CONTEXT ||
        !eglMakeCurrent(engine.display, engine.surface, engine.surface, engine.context)) {
        LOGE("contesto EGL non creato");
        gl_teardown();
        return 0;
    }
    eglSwapInterval(engine.display, 1);
    if (!gfx_init() || !font_init()) {
        LOGE("motore grafico non inizializzato");
        gl_teardown();
        return 0;
    }
    engine.ready = 1;
    ui.dirty = 1;
    return 1;
}

static void refresh_insets(void) {
    float in[4] = {0, 0, 0, 0}, ime = 0;
    if (platform_insets(engine.dp, in, &ime)) {
        ui.inset[0] = in[0];
        ui.inset[1] = in[1];
        ui.inset[2] = in[2];
        ui.inset[3] = in[3];
        float kb = ime > in[2] ? ime - in[2] : 0;
        if (fabsf(kb - ui.ime) > 0.5f) ui.dirty = 1;
        /* tastiera chiusa (freccia giù, Indietro o "Fine"): il campo perde il focus, come sul sito */
        if (ui.ime > 40 && kb < 1 && ui.focus) ui_unfocus();
        ui.ime = kb;
    }
    engine.last_insets = now_seconds();
}

static void draw_frame(void) {
    if (!engine.ready) return;
    EGLint w = 0, h = 0;
    eglQuerySurface(engine.display, engine.surface, EGL_WIDTH, &w);
    eglQuerySurface(engine.display, engine.surface, EGL_HEIGHT, &h);
    if (w <= 0 || h <= 0) return;
    engine.width = w;
    engine.height = h;
    double t = now_seconds();
    ui.dt = (float)fmin(0.05, fmax(0.001, t - engine.last));
    engine.last = t;
    ui.time = (float)(t - engine.start);
    if (t - engine.last_insets > (ui.focus ? 0.2 : 1.0)) refresh_insets();
    ui.w = w / engine.dp;
    ui.h = h / engine.dp;
    ui.dirty = 0;
    ui_frame_begin();
    gfx_begin(w, h, engine.dp);
    app_frame();
    gfx_end();
    ui_frame_end();
    if (!eglSwapBuffers(engine.display, engine.surface)) {
        EGLint err = eglGetError();
        LOGE("eglSwapBuffers: 0x%x", err);
        if (err == EGL_CONTEXT_LOST || err == EGL_BAD_SURFACE) {
            gl_teardown();
            if (engine.app->window) gl_setup();
        }
    }
}

static int32_t on_input(struct android_app *app, AInputEvent *event) {
    (void)app;
    int type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
        float x = AMotionEvent_getX(event, 0) / engine.dp, y = AMotionEvent_getY(event, 0) / engine.dp;
        double time = AMotionEvent_getEventTime(event) / 1e9;
        switch (action) {
        case AMOTION_EVENT_ACTION_DOWN: ui_pointer_down(x, y, time); break;
        case AMOTION_EVENT_ACTION_MOVE: {
            size_t hist = AMotionEvent_getHistorySize(event);
            for (size_t i = 0; i < hist; ++i)
                ui_pointer_move(AMotionEvent_getHistoricalX(event, 0, i) / engine.dp,
                                AMotionEvent_getHistoricalY(event, 0, i) / engine.dp,
                                AMotionEvent_getHistoricalEventTime(event, i) / 1e9);
            ui_pointer_move(x, y, time);
            break;
        }
        case AMOTION_EVENT_ACTION_UP: ui_pointer_up(x, y, time); break;
        case AMOTION_EVENT_ACTION_CANCEL:
            ui.p.dragging = 1;
            ui_pointer_up(x, y, time);
            break;
        default: break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int code = AKeyEvent_getKeyCode(event);
        int action = AKeyEvent_getAction(event);
        if (code == AKEYCODE_BACK) {
            if (!app_can_go_back()) return 0;
            if (action == AKEY_EVENT_ACTION_UP) { ui.back = 1; ui.dirty = 1; }
            return 1;
        }
        if (code == AKEYCODE_VOLUME_UP || code == AKEYCODE_VOLUME_DOWN || code == AKEYCODE_VOLUME_MUTE) return 0;
        if (action != AKEY_EVENT_ACTION_DOWN) return ui.focus ? 1 : 0;
        if (!ui.focus) return 0;
        if (code == AKEYCODE_DEL) ui_key(KEY_BACKSPACE);
        else if (code == AKEYCODE_ENTER || code == AKEYCODE_NUMPAD_ENTER) ui_key(KEY_ENTER);
        else {
            int cp = platform_key_unicode(AInputEvent_getDeviceId(event), code, AKeyEvent_getMetaState(event));
            if (cp > 0) ui_key(cp);
        }
        return 1;
    }
    return 0;
}

static void on_command(struct android_app *app, int32_t cmd) {
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (app->window && !engine.ready) gl_setup();
        refresh_insets();
        break;
    case APP_CMD_TERM_WINDOW:
        gl_teardown();
        break;
    case APP_CMD_GAINED_FOCUS:
        engine.focused = 1;
        ui.dirty = 1;
        refresh_insets();
        break;
    case APP_CMD_LOST_FOCUS:
        engine.focused = 0;
        break;
    case APP_CMD_CONFIG_CHANGED:
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        engine.dp = AConfiguration_getDensity(app->config) / 160.0f;
        if (engine.dp <= 0) engine.dp = 2.75f;
        refresh_insets();
        ui.dirty = 1;
        break;
    case APP_CMD_PAUSE:
    case APP_CMD_SAVE_STATE:
        app_save();
        break;
    default:
        break;
    }
}

void android_main(struct android_app *app) {
    memset(&engine, 0, sizeof(engine));
    engine.app = app;
    engine.display = EGL_NO_DISPLAY;
    engine.surface = EGL_NO_SURFACE;
    engine.context = EGL_NO_CONTEXT;
    engine.start = engine.last = now_seconds();
    app->onAppCmd = on_command;
    app->onInputEvent = on_input;

    platform_init(app->activity);
    ct_set_java_vm(app->activity->vm);
    engine.dp = AConfiguration_getDensity(app->config) / 160.0f;
    if (engine.dp <= 0) engine.dp = 2.75f;
    S.theme = AConfiguration_getUiModeNight(app->config) == ACONFIGURATION_UI_MODE_NIGHT_NO ? 0 : 1;
    app_load();
    ui_apply_settings();
    updates_init();
    if (S.auto_update) updates_check();
    app_open(PG_HOME, 0);

    for (;;) {
        int animating = engine.ready && engine.focused && ui.dirty;
        int timeout = animating ? 0 : (engine.ready && ui.focus ? 250 : -1);
        int events;
        struct android_poll_source *source;
        while (ALooper_pollOnce(timeout, NULL, &events, (void **)&source) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                app_save();
                tools_free_all();
                gl_teardown();
                platform_release();
                return;
            }
            timeout = 0;
        }
        if (engine.ready && app->window) draw_frame();
    }
}
