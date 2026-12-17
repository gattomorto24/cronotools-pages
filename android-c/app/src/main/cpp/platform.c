#include "platform.h"

#include <android/bitmap.h>
#include <android/data_space.h>
#include <android/log.h>
#include <fcntl.h>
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

void platform_show_keyboard(int show) {
    if (!native_activity) return;
    if (show) ANativeActivity_showSoftInput(native_activity, ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED);
    else ANativeActivity_hideSoftInput(native_activity, 0);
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
