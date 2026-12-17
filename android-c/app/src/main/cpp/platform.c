#include "platform.h"

#include <android/bitmap.h>
#include <android/data_space.h>
#include <android/log.h>
#include <android/looper.h>
#include <pthread.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CronoPlatform", __VA_ARGS__)

static JavaVM *vm;
static JNIEnv *env;
static jobject activity;
static ANativeActivity *native_activity;
static char data_dir[512];
static void kb_install(ANativeActivity *a);

#define FRAME_BEGIN(n) do { if (!env || (*env)->PushLocalFrame(env, (n)) != 0) return 0; } while (0)
#define FRAME_END() (*env)->PopLocalFrame(env, NULL)

void platform_init(ANativeActivity *a) {
    native_activity = a;
    vm = a->vm;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
        if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) env = NULL;
    }
    if (env) activity = (*env)->NewGlobalRef(env, a->clazz);
    const char *base = a->internalDataPath && *a->internalDataPath ? a->internalDataPath : a->externalDataPath;
    snprintf(data_dir, sizeof(data_dir), "%s", base ? base : "");
    if (data_dir[0]) mkdir(data_dir, 0700);
    kb_install(a);
}

void platform_release(void) {
    if (env && activity) (*env)->DeleteGlobalRef(env, activity);
    activity = NULL;
    if (vm) (*vm)->DetachCurrentThread(vm);
    env = NULL;
}

JNIEnv *platform_env(void) { return env; }
jobject platform_activity(void) { return activity; }
const char *platform_data_dir(void) { return data_dir; }
JavaVM *platform_vm(void) { return vm; }

int platform_jni_check(void) {
    if (env && (*env)->ExceptionCheck(env)) {
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
        return 1;
    }
    return 0;
}

static jobject call_obj(jobject obj, const char *name, const char *sig, ...) {
    if (!obj) return NULL;
    jclass cls = (*env)->GetObjectClass(env, obj);
    jmethodID m = (*env)->GetMethodID(env, cls, name, sig);
    if (platform_jni_check() || !m) return NULL;
    va_list args;
    va_start(args, sig);
    jobject result = (*env)->CallObjectMethodV(env, obj, m, args);
    va_end(args);
    if (platform_jni_check()) return NULL;
    return result;
}

static jobject system_service(const char *name) {
    jstring s = (*env)->NewStringUTF(env, name);
    return call_obj(activity, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;", s);
}

static jobject parse_uri(const char *text) {
    jclass uri_class = (*env)->FindClass(env, "android/net/Uri");
    jmethodID parse = (*env)->GetStaticMethodID(env, uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
    jobject uri = (*env)->CallStaticObjectMethod(env, uri_class, parse, (*env)->NewStringUTF(env, text));
    return platform_jni_check() ? NULL : uri;
}

void platform_app_version(char *out, size_t size) {
    snprintf(out, size, "?");
    if (!env || (*env)->PushLocalFrame(env, 8) != 0) return;
    jobject pm = call_obj(activity, "getPackageManager", "()Landroid/content/pm/PackageManager;");
    jobject name = call_obj(activity, "getPackageName", "()Ljava/lang/String;");
    jobject info = NULL;
    if (pm && name) {
        jclass cls = (*env)->GetObjectClass(env, pm);
        jmethodID m = (*env)->GetMethodID(env, cls, "getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;");
        if (!platform_jni_check() && m) info = (*env)->CallObjectMethod(env, pm, m, name, 0);
        if (platform_jni_check()) info = NULL;
    }
    if (info) {
        jclass ic = (*env)->GetObjectClass(env, info);
        jfieldID f = (*env)->GetFieldID(env, ic, "versionName", "Ljava/lang/String;");
        jstring v = !platform_jni_check() && f ? (jstring)(*env)->GetObjectField(env, info, f) : NULL;
        if (v) {
            const char *c = (*env)->GetStringUTFChars(env, v, NULL);
            if (c) { snprintf(out, size, "%s", c); (*env)->ReleaseStringUTFChars(env, v, c); }
        }
    }
    (*env)->PopLocalFrame(env, NULL);
}

static jobject resolver(void) {
    return call_obj(activity, "getContentResolver", "()Landroid/content/ContentResolver;");
}

int platform_key_unicode(int device_id, int key_code, int meta_state) {
    FRAME_BEGIN(8);
    jclass kcm_class = (*env)->FindClass(env, "android/view/KeyCharacterMap");
    jmethodID load = (*env)->GetStaticMethodID(env, kcm_class, "load", "(I)Landroid/view/KeyCharacterMap;");
    jobject kcm = (*env)->CallStaticObjectMethod(env, kcm_class, load, device_id);
    int result = 0;
    if (!platform_jni_check() && kcm) {
        jmethodID get = (*env)->GetMethodID(env, kcm_class, "get", "(II)I");
        result = (*env)->CallIntMethod(env, kcm, get, key_code, meta_state);
        if (platform_jni_check()) result = 0;
    }
    FRAME_END();
    return result;
}

/* ---------- tastiera ----------
   Una vista nativa non riceve testo: senza un vero campo Android la tastiera manda come
   tasti solo le lettere semplici e perde accenti, € e simboli. Per questo, sul thread
   principale (l'unico che può toccare le viste), c'è un EditText invisibile: ha il focus,
   riceve il testo dalla tastiera e il thread dell'app lo legge a ogni frame.
   Al thread principale si arriva con una pipe registrata sul suo ALooper, catturato nelle
   callback di NativeActivity, che girano proprio lì. */

#define KB_CAP 16384
enum { KB_SHOW = 1, KB_HIDE, KB_SET, KB_SYNC };

static struct {
    pthread_mutex_t lock;
    ALooper *main_looper;     /* thread principale (UI) */
    ALooper *app_looper;      /* thread dell'app, da svegliare quando cambia il testo */
    int fd[2];
    /* richieste del thread dell'app */
    char want[KB_CAP];
    int want_kind, session;
    int sync_pending;
    /* testo letto dal campo, per la sessione got_session */
    char got[KB_CAP];
    int got_session;
    unsigned version, taken;
    /* solo thread principale */
    jobject edit;
    ANativeActivity *edit_owner;
} KB = {.lock = PTHREAD_MUTEX_INITIALIZER, .fd = {-1, -1}};

static void (*orig_focus_changed)(ANativeActivity *, int);
static void (*orig_window_created)(ANativeActivity *, ANativeWindow *);
static void (*orig_resume)(ANativeActivity *);

static int utf8_to_utf16(const char *in, jchar *out, int cap) {
    const unsigned char *p = (const unsigned char *)in;
    int n = 0;
    while (*p && n < cap - 1) {
        unsigned cp;
        if (*p < 0x80) cp = *p++;
        else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); p += 2; }
        else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu); p += 3; }
        else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
            cp = ((p[0] & 0x07u) << 18) | ((p[1] & 0x3Fu) << 12) | ((p[2] & 0x3Fu) << 6) | (p[3] & 0x3Fu); p += 4;
        } else { ++p; continue; }
        if (cp >= 0x10000) {
            if (n + 2 >= cap) break;
            cp -= 0x10000;
            out[n++] = (jchar)(0xD800 + (cp >> 10));
            out[n++] = (jchar)(0xDC00 + (cp & 0x3FF));
        } else out[n++] = (jchar)cp;
    }
    return n;
}

static void utf16_to_utf8(const jchar *in, int len, char *out, int cap) {
    int n = 0;
    for (int i = 0; i < len; ++i) {
        unsigned cp = in[i];
        if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < len && in[i + 1] >= 0xDC00 && in[i + 1] < 0xE000) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (in[i + 1] - 0xDC00u);
            ++i;
        }
        char b[4];
        int k;
        if (cp < 0x80) { b[0] = (char)cp; k = 1; }
        else if (cp < 0x800) { b[0] = (char)(0xC0 | (cp >> 6)); b[1] = (char)(0x80 | (cp & 0x3F)); k = 2; }
        else if (cp < 0x10000) { b[0] = (char)(0xE0 | (cp >> 12)); b[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[2] = (char)(0x80 | (cp & 0x3F)); k = 3; }
        else { b[0] = (char)(0xF0 | (cp >> 18)); b[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); b[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[3] = (char)(0x80 | (cp & 0x3F)); k = 4; }
        if (n + k >= cap) break;
        memcpy(out + n, b, (size_t)k);
        n += k;
    }
    out[n] = '\0';
}

/* --- thread principale --- */

static int m_check(JNIEnv *e) {
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionDescribe(e); (*e)->ExceptionClear(e); return 1; }
    return 0;
}

static void m_void(JNIEnv *e, jobject obj, const char *name, const char *sig, ...) {
    jclass c = (*e)->GetObjectClass(e, obj);
    jmethodID m = (*e)->GetMethodID(e, c, name, sig);
    if (!m) { m_check(e); return; }
    va_list ap;
    va_start(ap, sig);
    (*e)->CallVoidMethodV(e, obj, m, ap);
    va_end(ap);
    m_check(e);
}

static jobject m_obj(JNIEnv *e, jobject obj, const char *name, const char *sig, ...) {
    if (!obj) return NULL;
    jclass c = (*e)->GetObjectClass(e, obj);
    jmethodID m = (*e)->GetMethodID(e, c, name, sig);
    if (!m) { m_check(e); return NULL; }
    va_list ap;
    va_start(ap, sig);
    jobject r = (*e)->CallObjectMethodV(e, obj, m, ap);
    va_end(ap);
    return m_check(e) ? NULL : r;
}

static jboolean m_bool(JNIEnv *e, jobject obj, const char *name, const char *sig, ...) {
    jclass c = (*e)->GetObjectClass(e, obj);
    jmethodID m = (*e)->GetMethodID(e, c, name, sig);
    if (!m) { m_check(e); return JNI_FALSE; }
    va_list ap;
    va_start(ap, sig);
    jboolean r = (*e)->CallBooleanMethodV(e, obj, m, ap);
    va_end(ap);
    return m_check(e) ? JNI_FALSE : r;
}

static jobject m_imm(JNIEnv *e, jobject act) {
    return m_obj(e, act, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;", (*e)->NewStringUTF(e, "input_method"));
}

static void m_set_text(JNIEnv *e, const char *text) {
    static jchar u16[KB_CAP];
    int n = utf8_to_utf16(text, u16, KB_CAP);
    jstring js = (*e)->NewString(e, u16, n);
    m_void(e, KB.edit, "setText", "(Ljava/lang/CharSequence;)V", js);
    jobject cs = m_obj(e, KB.edit, "getText", "()Landroid/text/Editable;");
    int len = cs ? (*e)->CallIntMethod(e, cs, (*e)->GetMethodID(e, (*e)->GetObjectClass(e, cs), "length", "()I")) : 0;
    m_check(e);
    m_void(e, KB.edit, "setSelection", "(I)V", len);
}

static int m_ensure_edit(JNIEnv *e, ANativeActivity *a) {
    if (KB.edit && KB.edit_owner == a) return 1;
    if (KB.edit) { (*e)->DeleteGlobalRef(e, KB.edit); KB.edit = NULL; }
    jclass ec = (*e)->FindClass(e, "android/widget/EditText");
    if (!ec || m_check(e)) return 0;
    jobject edit = (*e)->NewObject(e, ec, (*e)->GetMethodID(e, ec, "<init>", "(Landroid/content/Context;)V"), a->clazz);
    if (!edit || m_check(e)) return 0;
    jclass lc = (*e)->FindClass(e, "android/view/ViewGroup$LayoutParams");
    jobject lp = (*e)->NewObject(e, lc, (*e)->GetMethodID(e, lc, "<init>", "(II)V"), 1, 1);
    if (!lp || m_check(e)) return 0;
    m_void(e, edit, "setAlpha", "(F)V", 0.0f);
    m_void(e, edit, "setBackground", "(Landroid/graphics/drawable/Drawable;)V", (jobject)NULL);
    m_void(e, a->clazz, "addContentView", "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V", edit, lp);
    if (m_check(e)) return 0;
    KB.edit = (*e)->NewGlobalRef(e, edit);
    KB.edit_owner = a;
    return 1;
}

static void m_show(JNIEnv *e, ANativeActivity *a) {
    static char text[KB_CAP];
    int kind, session;
    pthread_mutex_lock(&KB.lock);
    memcpy(text, KB.want, KB_CAP);
    kind = KB.want_kind;
    session = KB.session;
    pthread_mutex_unlock(&KB.lock);
    if (!m_ensure_edit(e, a)) { ANativeActivity_showSoftInput(a, ANATIVEACTIVITY_SHOW_SOFT_INPUT_IMPLICIT); return; }
    /* testo semplice (niente maiuscole automatiche: nei kit si scrive anche codice); con "a capo" per i campi su più righe; numeri per le dimensioni */
    int type = kind == 1 ? (0x1 | 0x20000) : kind == 2 ? 0x2 : 0x1;
    int ime = 0x10000000 | 0x2000000 | (kind == 1 ? 0 : 6);   /* NO_EXTRACT_UI, NO_FULLSCREEN, DONE */
    m_void(e, KB.edit, "setInputType", "(I)V", type);
    m_void(e, KB.edit, "setImeOptions", "(I)V", ime);
    m_set_text(e, text);
    pthread_mutex_lock(&KB.lock);
    memcpy(KB.got, text, KB_CAP);
    KB.got_session = session;
    pthread_mutex_unlock(&KB.lock);
    m_void(e, KB.edit, "setFocusable", "(Z)V", JNI_TRUE);
    m_void(e, KB.edit, "setFocusableInTouchMode", "(Z)V", JNI_TRUE);
    m_bool(e, KB.edit, "requestFocus", "()Z");
    jobject imm = m_imm(e, a->clazz);
    if (imm) {
        m_void(e, imm, "restartInput", "(Landroid/view/View;)V", KB.edit);
        m_bool(e, imm, "showSoftInput", "(Landroid/view/View;I)Z", KB.edit, 0);
    }
}

static void m_hide(JNIEnv *e, ANativeActivity *a) {
    if (!KB.edit || KB.edit_owner != a) { ANativeActivity_hideSoftInput(a, 0); return; }
    jobject imm = m_imm(e, a->clazz);
    jobject token = m_obj(e, KB.edit, "getWindowToken", "()Landroid/os/IBinder;");
    if (imm && token) m_bool(e, imm, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z", token, 0);
    m_void(e, KB.edit, "setFocusableInTouchMode", "(Z)V", JNI_FALSE);
    m_void(e, KB.edit, "setFocusable", "(Z)V", JNI_FALSE);
    m_void(e, KB.edit, "clearFocus", "()V");
}

static void m_set(JNIEnv *e, ANativeActivity *a) {
    static char text[KB_CAP];
    if (!KB.edit || KB.edit_owner != a) return;
    pthread_mutex_lock(&KB.lock);
    memcpy(text, KB.want, KB_CAP);
    pthread_mutex_unlock(&KB.lock);
    m_set_text(e, text);
    pthread_mutex_lock(&KB.lock);
    memcpy(KB.got, text, KB_CAP);
    pthread_mutex_unlock(&KB.lock);
}

static void m_sync(JNIEnv *e, ANativeActivity *a) {
    static char text[KB_CAP];
    pthread_mutex_lock(&KB.lock);
    KB.sync_pending = 0;
    pthread_mutex_unlock(&KB.lock);
    if (!KB.edit || KB.edit_owner != a) return;
    jobject editable = m_obj(e, KB.edit, "getText", "()Landroid/text/Editable;");
    jstring js = editable ? m_obj(e, editable, "toString", "()Ljava/lang/String;") : NULL;
    if (!js) return;
    int len = (*e)->GetStringLength(e, js);
    const jchar *chars = (*e)->GetStringChars(e, js, NULL);
    if (!chars) { m_check(e); return; }
    utf16_to_utf8(chars, len, text, KB_CAP);
    (*e)->ReleaseStringChars(e, js, chars);
    int changed = 0;
    pthread_mutex_lock(&KB.lock);
    if (strcmp(text, KB.got) != 0) {
        memcpy(KB.got, text, KB_CAP);
        KB.version++;
        changed = 1;
    }
    pthread_mutex_unlock(&KB.lock);
    if (changed && KB.app_looper) ALooper_wake(KB.app_looper);
}

static int kb_main_callback(int fd, int events, void *data) {
    (void)events; (void)data;
    unsigned char cmds[64];
    ssize_t n;
    ANativeActivity *a = native_activity;
    JNIEnv *e = a ? a->env : NULL;
    while ((n = read(fd, cmds, sizeof(cmds))) > 0) {
        if (!e) continue;
        if ((*e)->PushLocalFrame(e, 64) != 0) { m_check(e); continue; }
        for (ssize_t i = 0; i < n; ++i) {
            switch (cmds[i]) {
            case KB_SHOW: m_show(e, a); break;
            case KB_HIDE: m_hide(e, a); break;
            case KB_SET: m_set(e, a); break;
            case KB_SYNC: m_sync(e, a); break;
            default: break;
            }
        }
        (*e)->PopLocalFrame(e, NULL);
    }
    return 1;
}

/* Chiamata nelle callback di NativeActivity, cioè sul thread principale. */
static void kb_capture_main_looper(void) {
    if (__atomic_load_n(&KB.main_looper, __ATOMIC_ACQUIRE)) return;
    ALooper *looper = ALooper_forThread();
    if (!looper) return;
    if (pipe2(KB.fd, O_CLOEXEC | O_NONBLOCK) != 0) return;
    ALooper_acquire(looper);
    if (ALooper_addFd(looper, KB.fd[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, kb_main_callback, NULL) != 1) {
        ALooper_release(looper);
        close(KB.fd[0]); close(KB.fd[1]);
        KB.fd[0] = KB.fd[1] = -1;
        return;
    }
    __atomic_store_n(&KB.main_looper, looper, __ATOMIC_RELEASE);
}

static void wrap_focus_changed(ANativeActivity *a, int focused) {
    kb_capture_main_looper();
    if (orig_focus_changed) orig_focus_changed(a, focused);
}
static void wrap_window_created(ANativeActivity *a, ANativeWindow *w) {
    kb_capture_main_looper();
    if (orig_window_created) orig_window_created(a, w);
}
static void wrap_resume(ANativeActivity *a) {
    kb_capture_main_looper();
    if (orig_resume) orig_resume(a);
}

static void kb_install(ANativeActivity *a) {
    KB.app_looper = ALooper_forThread();
    if (KB.app_looper) ALooper_acquire(KB.app_looper);
    if (a->callbacks->onWindowFocusChanged != wrap_focus_changed) {
        orig_focus_changed = a->callbacks->onWindowFocusChanged;
        a->callbacks->onWindowFocusChanged = wrap_focus_changed;
    }
    if (a->callbacks->onNativeWindowCreated != wrap_window_created) {
        orig_window_created = a->callbacks->onNativeWindowCreated;
        a->callbacks->onNativeWindowCreated = wrap_window_created;
    }
    if (a->callbacks->onResume != wrap_resume) {
        orig_resume = a->callbacks->onResume;
        a->callbacks->onResume = wrap_resume;
    }
}

static int kb_post(unsigned char cmd) {
    if (!__atomic_load_n(&KB.main_looper, __ATOMIC_ACQUIRE) || KB.fd[1] < 0) return 0;
    return write(KB.fd[1], &cmd, 1) == 1;
}

/* --- percorso di riserva: solo tastiera, il testo arriva come tasti --- */
static int ime_call(int show) {
    FRAME_BEGIN(16);
    int ok = 0;
    jobject imm = system_service("input_method");
    jobject window = call_obj(activity, "getWindow", "()Landroid/view/Window;");
    jobject decor = call_obj(window, "getDecorView", "()Landroid/view/View;");
    if (!platform_jni_check() && imm && decor) {
        jclass ic = (*env)->GetObjectClass(env, imm);
        if (show) {
            jmethodID m = (*env)->GetMethodID(env, ic, "showSoftInput", "(Landroid/view/View;I)Z");
            ok = (*env)->CallBooleanMethod(env, imm, m, decor, 0) ? 1 : 0;
        } else {
            jobject token = call_obj(decor, "getWindowToken", "()Landroid/os/IBinder;");
            jmethodID m = (*env)->GetMethodID(env, ic, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z");
            if (token) ok = (*env)->CallBooleanMethod(env, imm, m, token, 0) ? 1 : 0;
        }
        if (platform_jni_check()) ok = 0;
    }
    FRAME_END();
    return ok;
}

/* --- thread dell'app --- */

int platform_keyboard_open(const char *text, int kind) {
    if (!native_activity) return 0;
    pthread_mutex_lock(&KB.lock);
    snprintf(KB.want, KB_CAP, "%s", text ? text : "");
    KB.want_kind = kind;
    KB.session++;
    pthread_mutex_unlock(&KB.lock);
    if (kb_post(KB_SHOW)) return 1;
    if (!ime_call(1)) ANativeActivity_showSoftInput(native_activity, ANATIVEACTIVITY_SHOW_SOFT_INPUT_IMPLICIT);
    return 0;
}

void platform_keyboard_close(void) {
    if (!native_activity) return;
    if (kb_post(KB_HIDE)) return;
    if (!ime_call(0)) ANativeActivity_hideSoftInput(native_activity, 0);
}

void platform_keyboard_set(const char *text) {
    pthread_mutex_lock(&KB.lock);
    snprintf(KB.want, KB_CAP, "%s", text ? text : "");
    pthread_mutex_unlock(&KB.lock);
    kb_post(KB_SET);
}

int platform_keyboard_poll(char *buf, int cap) {
    int got = 0, ask = 0;
    pthread_mutex_lock(&KB.lock);
    if (KB.version != KB.taken && KB.got_session == KB.session) {
        KB.taken = KB.version;
        snprintf(buf, (size_t)cap, "%s", KB.got);
        got = 1;
    }
    if (!KB.sync_pending) { KB.sync_pending = 1; ask = 1; }
    pthread_mutex_unlock(&KB.lock);
    if (ask && !kb_post(KB_SYNC)) {
        pthread_mutex_lock(&KB.lock);
        KB.sync_pending = 0;
        pthread_mutex_unlock(&KB.lock);
    }
    return got;
}

void platform_show_keyboard(int show) {
    if (show) platform_keyboard_open("", 0);
    else platform_keyboard_close();
}

int platform_insets(float dp, float out[4], float *ime) {
    FRAME_BEGIN(16);
    int ok = 0;
    jobject window = call_obj(activity, "getWindow", "()Landroid/view/Window;");
    jobject decor = call_obj(window, "getDecorView", "()Landroid/view/View;");
    jobject insets = call_obj(decor, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
    if (insets) {
        jclass type_class = (*env)->FindClass(env, "android/view/WindowInsets$Type");
        jmethodID bars = (*env)->GetStaticMethodID(env, type_class, "systemBars", "()I");
        jmethodID cutout = (*env)->GetStaticMethodID(env, type_class, "displayCutout", "()I");
        jmethodID ime_type = (*env)->GetStaticMethodID(env, type_class, "ime", "()I");
        if (!platform_jni_check()) {
            jint mask = (*env)->CallStaticIntMethod(env, type_class, bars) |
                        (*env)->CallStaticIntMethod(env, type_class, cutout);
            jint ime_mask = (*env)->CallStaticIntMethod(env, type_class, ime_type);
            jobject sys = call_obj(insets, "getInsets", "(I)Landroid/graphics/Insets;", mask);
            jobject kb = call_obj(insets, "getInsets", "(I)Landroid/graphics/Insets;", ime_mask);
            if (sys) {
                jclass ic = (*env)->GetObjectClass(env, sys);
                jfieldID ft = (*env)->GetFieldID(env, ic, "top", "I");
                jfieldID fr = (*env)->GetFieldID(env, ic, "right", "I");
                jfieldID fb = (*env)->GetFieldID(env, ic, "bottom", "I");
                jfieldID fl = (*env)->GetFieldID(env, ic, "left", "I");
                out[0] = (*env)->GetIntField(env, sys, ft) / dp;
                out[1] = (*env)->GetIntField(env, sys, fr) / dp;
                out[2] = (*env)->GetIntField(env, sys, fb) / dp;
                out[3] = (*env)->GetIntField(env, sys, fl) / dp;
                if (ime) *ime = kb ? (*env)->GetIntField(env, kb, fb) / dp : 0;
                ok = !platform_jni_check();
            }
        }
    }
    FRAME_END();
    return ok;
}

int platform_clipboard_set(const char *text) {
    FRAME_BEGIN(16);
    int ok = 0;
    jobject cm = system_service("clipboard");
    jclass clip_class = (*env)->FindClass(env, "android/content/ClipData");
    jmethodID plain = (*env)->GetStaticMethodID(env, clip_class, "newPlainText",
        "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
    if (cm && !platform_jni_check()) {
        jobject clip = (*env)->CallStaticObjectMethod(env, clip_class, plain, (*env)->NewStringUTF(env, "CronoTools"),
                                                      (*env)->NewStringUTF(env, text));
        if (!platform_jni_check() && clip) {
            jclass cmc = (*env)->GetObjectClass(env, cm);
            jmethodID set = (*env)->GetMethodID(env, cmc, "setPrimaryClip", "(Landroid/content/ClipData;)V");
            (*env)->CallVoidMethod(env, cm, set, clip);
            ok = !platform_jni_check();
        }
    }
    FRAME_END();
    return ok;
}

char *platform_clipboard_get(void) {
    if (!env || (*env)->PushLocalFrame(env, 16) != 0) return NULL;
    char *result = NULL;
    jobject cm = system_service("clipboard");
    jobject clip = call_obj(cm, "getPrimaryClip", "()Landroid/content/ClipData;");
    jobject item = clip ? call_obj(clip, "getItemAt", "(I)Landroid/content/ClipData$Item;", 0) : NULL;
    jobject seq = item ? call_obj(item, "coerceToText", "(Landroid/content/Context;)Ljava/lang/CharSequence;", activity) : NULL;
    jobject str = seq ? call_obj(seq, "toString", "()Ljava/lang/String;") : NULL;
    if (str) {
        const char *chars = (*env)->GetStringUTFChars(env, (jstring)str, NULL);
        if (chars) {
            result = strdup(chars);
            (*env)->ReleaseStringUTFChars(env, (jstring)str, chars);
        }
    }
    (*env)->PopLocalFrame(env, NULL);
    return result;
}

static int start_intent(jobject intent) {
    jclass ic = (*env)->GetObjectClass(env, intent);
    jmethodID flags = (*env)->GetMethodID(env, ic, "addFlags", "(I)Landroid/content/Intent;");
    (*env)->CallObjectMethod(env, intent, flags, 0x10000000);
    jclass ac = (*env)->GetObjectClass(env, activity);
    jmethodID start = (*env)->GetMethodID(env, ac, "startActivity", "(Landroid/content/Intent;)V");
    (*env)->CallVoidMethod(env, activity, start, intent);
    return !platform_jni_check();
}

int platform_open_url(const char *url) {
    FRAME_BEGIN(16);
    jclass ic = (*env)->FindClass(env, "android/content/Intent");
    jmethodID ctor = (*env)->GetMethodID(env, ic, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V");
    jobject uri = parse_uri(url);
    int ok = 0;
    if (uri) {
        jobject intent = (*env)->NewObject(env, ic, ctor, (*env)->NewStringUTF(env, "android.intent.action.VIEW"), uri);
        ok = intent && !platform_jni_check() && start_intent(intent);
    }
    FRAME_END();
    return ok;
}

int platform_install_apk(const char *uri_text) {
    FRAME_BEGIN(16);
    int ok = 0;
    jobject uri = parse_uri(uri_text);
    jclass ic = (*env)->FindClass(env, "android/content/Intent");
    jmethodID ctor = (*env)->GetMethodID(env, ic, "<init>", "(Ljava/lang/String;)V");
    jobject intent = uri ? (*env)->NewObject(env, ic, ctor, (*env)->NewStringUTF(env, "android.intent.action.VIEW")) : NULL;
    if (intent && !platform_jni_check()) {
        jmethodID set = (*env)->GetMethodID(env, ic, "setDataAndType", "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;");
        (*env)->CallObjectMethod(env, intent, set, uri, (*env)->NewStringUTF(env, "application/vnd.android.package-archive"));
        jmethodID flags = (*env)->GetMethodID(env, ic, "addFlags", "(I)Landroid/content/Intent;");
        (*env)->CallObjectMethod(env, intent, flags, 0x00000001); /* FLAG_GRANT_READ_URI_PERMISSION */
        ok = !platform_jni_check() && start_intent(intent);
    }
    FRAME_END();
    return ok;
}

int platform_share_text(const char *text) {
    FRAME_BEGIN(16);
    jclass ic = (*env)->FindClass(env, "android/content/Intent");
    jmethodID ctor = (*env)->GetMethodID(env, ic, "<init>", "(Ljava/lang/String;)V");
    jobject intent = (*env)->NewObject(env, ic, ctor, (*env)->NewStringUTF(env, "android.intent.action.SEND"));
    jmethodID type = (*env)->GetMethodID(env, ic, "setType", "(Ljava/lang/String;)Landroid/content/Intent;");
    jmethodID put = (*env)->GetMethodID(env, ic, "putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;");
    jmethodID chooser = (*env)->GetStaticMethodID(env, ic, "createChooser",
        "(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;");
    int ok = 0;
    if (intent && !platform_jni_check()) {
        (*env)->CallObjectMethod(env, intent, type, (*env)->NewStringUTF(env, "text/plain"));
        (*env)->CallObjectMethod(env, intent, put, (*env)->NewStringUTF(env, "android.intent.extra.TEXT"),
                                 (*env)->NewStringUTF(env, text));
        jobject chosen = (*env)->CallStaticObjectMethod(env, ic, chooser, intent, (*env)->NewStringUTF(env, "Condividi"));
        ok = chosen && !platform_jni_check() && start_intent(chosen);
    }
    FRAME_END();
    return ok;
}

int platform_save_download(const char *name, const char *mime, const void *data, size_t size,
                           char *message, size_t message_size) {
    if (message && message_size) message[0] = '\0';
    FRAME_BEGIN(32);
    int ok = 0;
    jclass values_class = (*env)->FindClass(env, "android/content/ContentValues");
    jobject values = (*env)->NewObject(env, values_class, (*env)->GetMethodID(env, values_class, "<init>", "()V"));
    jmethodID put = (*env)->GetMethodID(env, values_class, "put", "(Ljava/lang/String;Ljava/lang/String;)V");
    const char *keys[] = {"_display_name", "mime_type", "relative_path"};
    const char *vals[] = {name, mime, "Download/CronoTools"};
    for (int i = 0; i < 3; ++i)
        (*env)->CallVoidMethod(env, values, put, (*env)->NewStringUTF(env, keys[i]), (*env)->NewStringUTF(env, vals[i]));
    jclass downloads = (*env)->FindClass(env, "android/provider/MediaStore$Downloads");
    jfieldID uri_field = (*env)->GetStaticFieldID(env, downloads, "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;");
    jobject base = platform_jni_check() ? NULL : (*env)->GetStaticObjectField(env, downloads, uri_field);
    jobject res = resolver();
    jobject item = base && res ? call_obj(res, "insert", "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;", base, values) : NULL;
    jobject stream = item ? call_obj(res, "openOutputStream", "(Landroid/net/Uri;)Ljava/io/OutputStream;", item) : NULL;
    if (stream) {
        jclass sc = (*env)->GetObjectClass(env, stream);
        jmethodID write = (*env)->GetMethodID(env, sc, "write", "([BII)V");
        jmethodID close = (*env)->GetMethodID(env, sc, "close", "()V");
        const size_t chunk = 65536;
        jbyteArray buffer = (*env)->NewByteArray(env, (jsize)chunk);
        ok = buffer != NULL;
        for (size_t at = 0; ok && at < size; at += chunk) {
            size_t n = size - at < chunk ? size - at : chunk;
            (*env)->SetByteArrayRegion(env, buffer, 0, (jsize)n, (const jbyte *)data + at);
            (*env)->CallVoidMethod(env, stream, write, buffer, 0, (jint)n);
            if (platform_jni_check()) ok = 0;
        }
        (*env)->CallVoidMethod(env, stream, close);
        if (platform_jni_check()) ok = 0;
    }
    if (!ok && item && res) {
        jclass rc = (*env)->GetObjectClass(env, res);
        jmethodID del = (*env)->GetMethodID(env, rc, "delete", "(Landroid/net/Uri;Ljava/lang/String;[Ljava/lang/String;)I");
        (*env)->CallIntMethod(env, res, del, item, NULL, NULL);
        platform_jni_check();
    }
    if (message && message_size)
        snprintf(message, message_size, ok ? "Salvato in Download/CronoTools: %s" : "Impossibile salvare %s in Download.", name);
    FRAME_END();
    return ok;
}

/* ---------- multimedia ---------- */

static int check_permission(const char *name) {
    jclass ac = (*env)->GetObjectClass(env, activity);
    jmethodID check = (*env)->GetMethodID(env, ac, "checkSelfPermission", "(Ljava/lang/String;)I");
    jint r = (*env)->CallIntMethod(env, activity, check, (*env)->NewStringUTF(env, name));
    return !platform_jni_check() && r == 0;
}

static int sdk_int(void) {
    jclass v = (*env)->FindClass(env, "android/os/Build$VERSION");
    jfieldID f = (*env)->GetStaticFieldID(env, v, "SDK_INT", "I");
    int sdk = platform_jni_check() ? 30 : (*env)->GetStaticIntField(env, v, f);
    return sdk;
}

int platform_media_permission(int video, int request) {
    FRAME_BEGIN(24);
    int sdk = sdk_int();
    const char *main_perm = sdk >= 33 ? (video ? "android.permission.READ_MEDIA_VIDEO" : "android.permission.READ_MEDIA_IMAGES")
                                      : "android.permission.READ_EXTERNAL_STORAGE";
    int granted = check_permission(main_perm) ||
                  (sdk >= 34 && check_permission("android.permission.READ_MEDIA_VISUAL_USER_SELECTED"));
    if (!granted && request) {
        jclass sc = (*env)->FindClass(env, "java/lang/String");
        int count = sdk >= 34 ? 2 : 1;
        jobjectArray arr = (*env)->NewObjectArray(env, count, sc, NULL);
        (*env)->SetObjectArrayElement(env, arr, 0, (*env)->NewStringUTF(env, main_perm));
        if (sdk >= 34)
            (*env)->SetObjectArrayElement(env, arr, 1, (*env)->NewStringUTF(env, "android.permission.READ_MEDIA_VISUAL_USER_SELECTED"));
        jclass ac = (*env)->GetObjectClass(env, activity);
        jmethodID req = (*env)->GetMethodID(env, ac, "requestPermissions", "([Ljava/lang/String;I)V");
        (*env)->CallVoidMethod(env, activity, req, arr, 7102);
        platform_jni_check();
    }
    FRAME_END();
    return granted;
}

int platform_media_query(int video, MediaItem *items, int capacity) {
    FRAME_BEGIN(48);
    int count = 0;
    jclass media_class = (*env)->FindClass(env, video ? "android/provider/MediaStore$Video$Media" : "android/provider/MediaStore$Images$Media");
    jfieldID uri_field = (*env)->GetStaticFieldID(env, media_class, "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;");
    jobject base = platform_jni_check() ? NULL : (*env)->GetStaticObjectField(env, media_class, uri_field);
    const char *columns[] = {"_id", "_display_name", "_size", "width", "height", "duration"};
    int ncol = video ? 6 : 5;
    jclass string_class = (*env)->FindClass(env, "java/lang/String");
    jobjectArray projection = (*env)->NewObjectArray(env, ncol, string_class, NULL);
    for (int i = 0; i < ncol; ++i) (*env)->SetObjectArrayElement(env, projection, i, (*env)->NewStringUTF(env, columns[i]));
    jobject res = resolver();
    jobject cursor = base && res ? call_obj(res, "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
        /* gli SVG non hanno un decoder di sistema: non si possono aprire, quindi non li mostriamo */
        base, projection, video ? NULL : (*env)->NewStringUTF(env, "mime_type != 'image/svg+xml'"), NULL,
        (*env)->NewStringUTF(env, "date_modified DESC")) : NULL;
    if (cursor) {
        jclass cc = (*env)->GetObjectClass(env, cursor);
        jmethodID next = (*env)->GetMethodID(env, cc, "moveToNext", "()Z");
        jmethodID get_long = (*env)->GetMethodID(env, cc, "getLong", "(I)J");
        jmethodID get_int = (*env)->GetMethodID(env, cc, "getInt", "(I)I");
        jmethodID get_string = (*env)->GetMethodID(env, cc, "getString", "(I)Ljava/lang/String;");
        jmethodID close = (*env)->GetMethodID(env, cc, "close", "()V");
        jclass cu = (*env)->FindClass(env, "android/content/ContentUris");
        jmethodID with_id = (*env)->GetStaticMethodID(env, cu, "withAppendedId", "(Landroid/net/Uri;J)Landroid/net/Uri;");
        jclass uc = (*env)->FindClass(env, "android/net/Uri");
        jmethodID to_string = (*env)->GetMethodID(env, uc, "toString", "()Ljava/lang/String;");
        while (!platform_jni_check() && count < capacity && (*env)->CallBooleanMethod(env, cursor, next)) {
            if ((*env)->PushLocalFrame(env, 8) != 0) break;
            MediaItem *it = &items[count];
            memset(it, 0, sizeof(*it));
            jlong id = (*env)->CallLongMethod(env, cursor, get_long, 0);
            jstring name = (jstring)(*env)->CallObjectMethod(env, cursor, get_string, 1);
            it->bytes = (unsigned long long)(*env)->CallLongMethod(env, cursor, get_long, 2);
            it->width = (*env)->CallIntMethod(env, cursor, get_int, 3);
            it->height = (*env)->CallIntMethod(env, cursor, get_int, 4);
            if (video) it->duration_ms = (*env)->CallLongMethod(env, cursor, get_long, 5);
            jobject uri = (*env)->CallStaticObjectMethod(env, cu, with_id, base, id);
            jstring us = uri ? (jstring)(*env)->CallObjectMethod(env, uri, to_string) : NULL;
            if (!platform_jni_check() && us) {
                const char *u = (*env)->GetStringUTFChars(env, us, NULL);
                snprintf(it->uri, sizeof(it->uri), "%s", u ? u : "");
                if (u) (*env)->ReleaseStringUTFChars(env, us, u);
                if (name) {
                    const char *n = (*env)->GetStringUTFChars(env, name, NULL);
                    snprintf(it->name, sizeof(it->name), "%s", n ? n : "");
                    if (n) (*env)->ReleaseStringUTFChars(env, name, n);
                }
                if (it->uri[0]) count++;
            }
            (*env)->PopLocalFrame(env, NULL);
        }
        (*env)->CallVoidMethod(env, cursor, close);
        platform_jni_check();
    }
    FRAME_END();
    return count;
}

int platform_open_fd(const char *uri) {
    if (strncmp(uri, "content://", 10) != 0) return open(uri, O_RDONLY | O_CLOEXEC);
    if (!env || (*env)->PushLocalFrame(env, 16) != 0) return -1;
    int fd = -1;
    jobject u = parse_uri(uri);
    jobject res = resolver();
    jobject pfd = u && res ? call_obj(res, "openFileDescriptor",
        "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;", u, (*env)->NewStringUTF(env, "r")) : NULL;
    if (pfd) {
        jclass pc = (*env)->GetObjectClass(env, pfd);
        jmethodID detach = (*env)->GetMethodID(env, pc, "detachFd", "()I");
        fd = (*env)->CallIntMethod(env, pfd, detach);
        if (platform_jni_check()) fd = -1;
    }
    (*env)->PopLocalFrame(env, NULL);
    return fd;
}

/* Bitmap Java -> RGBA non premoltiplicato. */
static int bitmap_rgba(jobject bitmap, unsigned char **rgba, int *width, int *height) {
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS) return 0;
    if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888) {
        jclass cfg = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
        jfieldID f = (*env)->GetStaticFieldID(env, cfg, "ARGB_8888", "Landroid/graphics/Bitmap$Config;");
        jobject argb = (*env)->GetStaticObjectField(env, cfg, f);
        jobject copy = call_obj(bitmap, "copy", "(Landroid/graphics/Bitmap$Config;Z)Landroid/graphics/Bitmap;", argb, JNI_FALSE);
        if (!copy) return 0;
        bitmap = copy;
        if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS ||
            info.format != ANDROID_BITMAP_FORMAT_RGBA_8888) return 0;
    }
    void *pixels = NULL;
    if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS || !pixels) return 0;
    unsigned char *out = malloc((size_t)info.width * info.height * 4);
    if (out) {
        for (uint32_t y = 0; y < info.height; ++y) {
            const unsigned char *src = (const unsigned char *)pixels + (size_t)y * info.stride;
            unsigned char *dst = out + (size_t)y * info.width * 4;
            for (uint32_t x = 0; x < info.width; ++x) {
                unsigned a = src[x * 4 + 3];
                if (a == 255 || a == 0) memcpy(dst + x * 4, src + x * 4, 4);
                else {
                    for (int k = 0; k < 3; ++k) {
                        unsigned v = (src[x * 4 + k] * 255u + a / 2) / a;
                        dst[x * 4 + k] = (unsigned char)(v > 255 ? 255 : v);
                    }
                    dst[x * 4 + 3] = (unsigned char)a;
                }
            }
        }
    }
    AndroidBitmap_unlockPixels(env, bitmap);
    if (!out) return 0;
    *rgba = out;
    *width = (int)info.width;
    *height = (int)info.height;
    return 1;
}

static void recycle(jobject bitmap) {
    if (!bitmap) return;
    jclass bc = (*env)->GetObjectClass(env, bitmap);
    jmethodID r = (*env)->GetMethodID(env, bc, "recycle", "()V");
    (*env)->CallVoidMethod(env, bitmap, r);
    platform_jni_check();
}

int platform_thumbnail(const char *uri, int size, unsigned char **rgba, int *width, int *height) {
    FRAME_BEGIN(16);
    int ok = 0;
    jobject u = parse_uri(uri);
    jclass size_class = (*env)->FindClass(env, "android/util/Size");
    jobject sz = (*env)->NewObject(env, size_class, (*env)->GetMethodID(env, size_class, "<init>", "(II)V"), size, size);
    jobject res = resolver();
    jobject bmp = u && sz && res ? call_obj(res, "loadThumbnail",
        "(Landroid/net/Uri;Landroid/util/Size;Landroid/os/CancellationSignal;)Landroid/graphics/Bitmap;", u, sz, NULL) : NULL;
    if (bmp) {
        ok = bitmap_rgba(bmp, rgba, width, height);
        recycle(bmp);
    }
    FRAME_END();
    return ok;
}

int platform_video_frame(const char *uri, long long time_us, int max_size,
                         unsigned char **rgba, int *width, int *height) {
    FRAME_BEGIN(16);
    int ok = 0;
    jclass rc = (*env)->FindClass(env, "android/media/MediaMetadataRetriever");
    jobject r = (*env)->NewObject(env, rc, (*env)->GetMethodID(env, rc, "<init>", "()V"));
    jobject u = parse_uri(uri);
    if (r && u && !platform_jni_check()) {
        jmethodID set = (*env)->GetMethodID(env, rc, "setDataSource", "(Landroid/content/Context;Landroid/net/Uri;)V");
        (*env)->CallVoidMethod(env, r, set, activity, u);
        if (!platform_jni_check()) {
            jmethodID frame = (*env)->GetMethodID(env, rc, "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;");
            jobject bmp = (*env)->CallObjectMethod(env, r, frame, (jlong)time_us, 2 /* OPTION_CLOSEST_SYNC */, max_size, max_size);
            if (!platform_jni_check() && bmp) {
                ok = bitmap_rgba(bmp, rgba, width, height);
                recycle(bmp);
            }
        }
        jmethodID release = (*env)->GetMethodID(env, rc, "release", "()V");
        (*env)->CallVoidMethod(env, r, release);
        platform_jni_check();
    }
    FRAME_END();
    return ok;
}

typedef struct { unsigned char *data; size_t size, cap; int failed; } Buffer;

static bool write_buffer(void *user, const void *data, size_t size) {
    Buffer *b = user;
    if (b->size + size > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 1 << 20;
        while (cap < b->size + size) cap *= 2;
        unsigned char *p = realloc(b->data, cap);
        if (!p) { b->failed = 1; return false; }
        b->data = p;
        b->cap = cap;
    }
    memcpy(b->data + b->size, data, size);
    b->size += size;
    return true;
}

int platform_encode_image(const unsigned char *rgba, int width, int height, int format, int quality,
                          unsigned char **out, size_t *out_size) {
    unsigned char *flat = NULL;
    const unsigned char *src = rgba;
    if (format == CT_FORMAT_JPG) {
        /* il JPG non ha trasparenza: fondo bianco come sul sito */
        flat = malloc((size_t)width * height * 4);
        if (!flat) return 0;
        for (size_t i = 0; i < (size_t)width * height; ++i) {
            unsigned a = rgba[i * 4 + 3];
            for (int k = 0; k < 3; ++k) flat[i * 4 + k] = (unsigned char)((rgba[i * 4 + k] * a + 255 * (255 - a) + 127) / 255);
            flat[i * 4 + 3] = 255;
        }
        src = flat;
    }
    AndroidBitmapInfo info;
    memset(&info, 0, sizeof(info));
    info.width = (uint32_t)width;
    info.height = (uint32_t)height;
    info.stride = (uint32_t)width * 4;
    info.format = ANDROID_BITMAP_FORMAT_RGBA_8888;
    info.flags = ANDROID_BITMAP_FLAGS_ALPHA_UNPREMUL;
    int32_t fmt = format == CT_FORMAT_JPG ? ANDROID_BITMAP_COMPRESS_FORMAT_JPEG :
                  format == CT_FORMAT_WEBP ? ANDROID_BITMAP_COMPRESS_FORMAT_WEBP_LOSSY : ANDROID_BITMAP_COMPRESS_FORMAT_PNG;
    Buffer b = {0};
    int r = AndroidBitmap_compress(&info, ADATASPACE_SRGB, src, fmt, quality, &b, write_buffer);
    free(flat);
    if (r != ANDROID_BITMAP_RESULT_SUCCESS || b.failed || !b.size) {
        free(b.data);
        return 0;
    }
    *out = b.data;
    *out_size = b.size;
    return 1;
}

static int read_file(const char *path, unsigned char **out, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = n > 0 ? malloc((size_t)n) : NULL;
    int ok = data && fread(data, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    if (!ok) { free(data); return 0; }
    *out = data;
    *out_size = (size_t)n;
    return 1;
}

int platform_encode_pdf(const unsigned char *rgba, int width, int height, unsigned char **out, size_t *out_size) {
    FRAME_BEGIN(32);
    int ok = 0;
    char path[600];
    snprintf(path, sizeof(path), "%s/export.pdf", data_dir);
    jclass bc = (*env)->FindClass(env, "android/graphics/Bitmap");
    jclass cfg = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jobject argb = (*env)->GetStaticObjectField(env, cfg, (*env)->GetStaticFieldID(env, cfg, "ARGB_8888", "Landroid/graphics/Bitmap$Config;"));
    jmethodID create = (*env)->GetStaticMethodID(env, bc, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bmp = platform_jni_check() ? NULL : (*env)->CallStaticObjectMethod(env, bc, create, width, height, argb);
    void *pixels = NULL;
    AndroidBitmapInfo info;
    if (bmp && !platform_jni_check() && AndroidBitmap_getInfo(env, bmp, &info) == ANDROID_BITMAP_RESULT_SUCCESS &&
        AndroidBitmap_lockPixels(env, bmp, &pixels) == ANDROID_BITMAP_RESULT_SUCCESS) {
        for (int y = 0; y < height; ++y) {
            unsigned char *dst = (unsigned char *)pixels + (size_t)y * info.stride;
            const unsigned char *src = rgba + (size_t)y * width * 4;
            for (int x = 0; x < width; ++x) {
                unsigned a = src[x * 4 + 3];
                for (int k = 0; k < 3; ++k) dst[x * 4 + k] = (unsigned char)((src[x * 4 + k] * a + 127) / 255);
                dst[x * 4 + 3] = (unsigned char)a;
            }
        }
        AndroidBitmap_unlockPixels(env, bmp);
        jclass dc = (*env)->FindClass(env, "android/graphics/pdf/PdfDocument");
        jclass bldc = (*env)->FindClass(env, "android/graphics/pdf/PdfDocument$PageInfo$Builder");
        jobject doc = (*env)->NewObject(env, dc, (*env)->GetMethodID(env, dc, "<init>", "()V"));
        jobject builder = (*env)->NewObject(env, bldc, (*env)->GetMethodID(env, bldc, "<init>", "(III)V"), width, height, 1);
        jobject page_info = call_obj(builder, "create", "()Landroid/graphics/pdf/PdfDocument$PageInfo;");
        jobject page = page_info ? call_obj(doc, "startPage", "(Landroid/graphics/pdf/PdfDocument$PageInfo;)Landroid/graphics/pdf/PdfDocument$Page;", page_info) : NULL;
        jobject canvas = page ? call_obj(page, "getCanvas", "()Landroid/graphics/Canvas;") : NULL;
        if (canvas) {
            jclass cc = (*env)->GetObjectClass(env, canvas);
            jmethodID draw = (*env)->GetMethodID(env, cc, "drawBitmap", "(Landroid/graphics/Bitmap;FFLandroid/graphics/Paint;)V");
            (*env)->CallVoidMethod(env, canvas, draw, bmp, 0.0f, 0.0f, NULL);
            jmethodID finish = (*env)->GetMethodID(env, dc, "finishPage", "(Landroid/graphics/pdf/PdfDocument$Page;)V");
            (*env)->CallVoidMethod(env, doc, finish, page);
            jclass fc = (*env)->FindClass(env, "java/io/FileOutputStream");
            jobject fos = (*env)->NewObject(env, fc, (*env)->GetMethodID(env, fc, "<init>", "(Ljava/lang/String;)V"),
                                            (*env)->NewStringUTF(env, path));
            if (!platform_jni_check() && fos) {
                jmethodID write = (*env)->GetMethodID(env, dc, "writeTo", "(Ljava/io/OutputStream;)V");
                (*env)->CallVoidMethod(env, doc, write, fos);
                int written = !platform_jni_check();
                (*env)->CallVoidMethod(env, fos, (*env)->GetMethodID(env, fc, "close", "()V"));
                ok = written && !platform_jni_check();
            }
        }
        if (doc) {
            (*env)->CallVoidMethod(env, doc, (*env)->GetMethodID(env, dc, "close", "()V"));
            platform_jni_check();
        }
        recycle(bmp);
    }
    FRAME_END();
    if (ok) ok = read_file(path, out, out_size);
    unlink(path);
    return ok;
}
