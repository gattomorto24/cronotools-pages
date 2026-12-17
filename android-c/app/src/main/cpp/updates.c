/* Aggiornamenti: legge le release del repository dall'API di GitHub in un thread a parte,
   così l'interfaccia non si ferma mentre aspetta la rete. */
#include "updates.h"
#include "platform.h"

#include <android/log.h>
#include <android/looper.h>
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CronoUpdates", __VA_ARGS__)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static UpdateInfo info;
static int running, notice;
static ALooper *main_looper;

void updates_init(void) {
    main_looper = ALooper_forThread();
    if (main_looper) ALooper_acquire(main_looper);
    pthread_mutex_lock(&lock);
    platform_app_version(info.installed, sizeof(info.installed));
    pthread_mutex_unlock(&lock);
}

void updates_get(UpdateInfo *out) {
    pthread_mutex_lock(&lock);
    *out = info;
    pthread_mutex_unlock(&lock);
}

int updates_take_notice(void) {
    pthread_mutex_lock(&lock);
    int n = notice;
    notice = 0;
    pthread_mutex_unlock(&lock);
    return n;
}

/* ---------- HTTP via HttpURLConnection ---------- */

static int jexc(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return 1;
    }
    return 0;
}

static char *http_get(JNIEnv *env, const char *address, int *status) {
    *status = 0;
    if ((*env)->PushLocalFrame(env, 32) != 0) return NULL;
    char *result = NULL;
    jclass url_class = (*env)->FindClass(env, "java/net/URL");
    jmethodID ctor = url_class ? (*env)->GetMethodID(env, url_class, "<init>", "(Ljava/lang/String;)V") : NULL;
    jobject url = !jexc(env) && ctor ? (*env)->NewObject(env, url_class, ctor, (*env)->NewStringUTF(env, address)) : NULL;
    jmethodID open = url ? (*env)->GetMethodID(env, url_class, "openConnection", "()Ljava/net/URLConnection;") : NULL;
    jobject conn = !jexc(env) && open ? (*env)->CallObjectMethod(env, url, open) : NULL;
    if (jexc(env) || !conn) goto done;
    jclass hc = (*env)->FindClass(env, "java/net/HttpURLConnection");
    jmethodID set_prop = (*env)->GetMethodID(env, hc, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    jmethodID set_ct = (*env)->GetMethodID(env, hc, "setConnectTimeout", "(I)V");
    jmethodID set_rt = (*env)->GetMethodID(env, hc, "setReadTimeout", "(I)V");
    jmethodID code = (*env)->GetMethodID(env, hc, "getResponseCode", "()I");
    jmethodID input = (*env)->GetMethodID(env, hc, "getInputStream", "()Ljava/io/InputStream;");
    jmethodID disconnect = (*env)->GetMethodID(env, hc, "disconnect", "()V");
    if (jexc(env)) goto done;
    (*env)->CallVoidMethod(env, conn, set_prop, (*env)->NewStringUTF(env, "Accept"), (*env)->NewStringUTF(env, "application/vnd.github+json"));
    (*env)->CallVoidMethod(env, conn, set_prop, (*env)->NewStringUTF(env, "User-Agent"), (*env)->NewStringUTF(env, "CronoTools-Android"));
    (*env)->CallVoidMethod(env, conn, set_ct, 10000);
    (*env)->CallVoidMethod(env, conn, set_rt, 10000);
    if (jexc(env)) goto done;
    *status = (*env)->CallIntMethod(env, conn, code);
    if (jexc(env)) { *status = 0; goto done; }
    if (*status == 200) {
        jobject in = (*env)->CallObjectMethod(env, conn, input);
        if (jexc(env) || !in) goto close;
        jclass is = (*env)->FindClass(env, "java/io/InputStream");
        jmethodID read = (*env)->GetMethodID(env, is, "read", "([B)I");
        jmethodID in_close = (*env)->GetMethodID(env, is, "close", "()V");
        jbyteArray chunk = (*env)->NewByteArray(env, 16384);
        size_t len = 0, cap = 65536;
        result = malloc(cap + 1);
        while (result) {
            jint n = (*env)->CallIntMethod(env, in, read, chunk);
            if (jexc(env)) { free(result); result = NULL; break; }
            if (n < 0) break;
            if (len + (size_t)n > 4u * 1024 * 1024) break;   /* limite di sicurezza */
            if (len + (size_t)n > cap) {
                cap = (len + (size_t)n) * 2;
                char *grown = realloc(result, cap + 1);
                if (!grown) { free(result); result = NULL; break; }
                result = grown;
            }
            (*env)->GetByteArrayRegion(env, chunk, 0, n, (jbyte *)result + len);
            len += (size_t)n;
        }
        if (result) result[len] = 0;
        (*env)->CallVoidMethod(env, in, in_close);
        jexc(env);
    }
close:
    (*env)->CallVoidMethod(env, conn, disconnect);
    jexc(env);
done:
    jexc(env);
    (*env)->PopLocalFrame(env, NULL);
    return result;
}

/* ---------- lettura minima del JSON di GitHub ---------- */

/* Copia la stringa JSON che segue "key": a partire da from (fino a limit). */
static const char *json_string(const char *from, const char *limit, const char *key, char *out, size_t size) {
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    out[0] = 0;
    const char *p = from;
    while ((p = strstr(p, pattern)) && (!limit || p < limit)) {
        const char *q = p + strlen(pattern);
        while (*q == ' ' || *q == '\n' || *q == '\r' || *q == '\t') q++;
        if (*q != ':') { p = q; continue; }
        q++;
        while (*q == ' ' || *q == '\n' || *q == '\r' || *q == '\t') q++;
        if (*q != '"') return NULL;  /* null o numero */
        q++;
        size_t n = 0;
        while (*q && *q != '"') {
            char c = *q++;
            if (c == '\\' && *q) {
                c = *q++;
                if (c == 'n') c = ' ';
                else if (c == 'u') { q += strlen(q) >= 4 ? 4 : strlen(q); c = '?'; }
            }
            if (n + 1 < size) out[n++] = c;
        }
        out[n] = 0;
        return q;
    }
    return NULL;
}

/* Trova un numero di versione come 3.6.1 o v3.7 dentro un testo. */
static int extract_version(const char *text, char *out, size_t size) {
    for (const char *p = text; *p; ++p) {
        if (!isdigit((unsigned char)*p)) continue;
        if (p > text && (isalnum((unsigned char)p[-1]) && p[-1] != 'v' && p[-1] != 'V')) continue;
        const char *q = p;
        int dots = 0;
        while (isdigit((unsigned char)*q) || (*q == '.' && isdigit((unsigned char)q[1]))) {
            if (*q == '.') dots++;
            q++;
        }
        if (dots >= 1) {
            size_t n = (size_t)(q - p);
            if (n >= size) n = size - 1;
            memcpy(out, p, n);
            out[n] = 0;
            return 1;
        }
        p = q - 1;
    }
    out[0] = 0;
    return 0;
}

static int compare_versions(const char *a, const char *b) {
    while (*a || *b) {
        long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') a++;
        if (*b == '.') b++;
        if (!isdigit((unsigned char)*a) && !isdigit((unsigned char)*b)) break;
    }
    return 0;
}

static void finish(UpdateState state) {
    pthread_mutex_lock(&lock);
    info.state = state;
    running = 0;
    if (state == UPD_AVAILABLE) notice = 1;
    pthread_mutex_unlock(&lock);
    if (main_looper) ALooper_wake(main_looper);
}

static void *worker(void *arg) {
    (void)arg;
    JavaVM *vm = platform_vm();
    JNIEnv *env = NULL;
    if (!vm || (*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK || !env) {
        finish(UPD_ERROR);
        return NULL;
    }
    int status = 0;
    char *json = http_get(env, "https://api.github.com/repos/" UPDATES_REPO "/releases?per_page=20", &status);
    (*vm)->DetachCurrentThread(vm);
    if (!json) {
        LOGE("richiesta release non riuscita (HTTP %d)", status);
        finish(status == 404 ? UPD_NONE : UPD_ERROR);
        return NULL;
    }

    /* Le release arrivano dalla più recente. Si sceglie la più nuova che allega un APK
       (altrimenti la più recente in assoluto); fra quelle numerate vince la versione più alta. */
    char installed[32];
    pthread_mutex_lock(&lock);
    snprintf(installed, sizeof(installed), "%s", info.installed);
    pthread_mutex_unlock(&lock);

    char best_version[32] = "", best_name[128] = "", best_page[300] = "", best_apk[400] = "";
    char first_name[128] = "", first_page[300] = "", first_apk[400] = "";
    int found = 0;
    const char *p = json;
    for (;;) {
        const char *tag_at = strstr(p, "\"tag_name\"");
        if (!tag_at) break;
        const char *next = strstr(tag_at + 10, "\"tag_name\"");
        char tag[96], name[128], apk[400] = "", page[300];
        json_string(tag_at, next, "tag_name", tag, sizeof(tag));
        json_string(tag_at, next, "name", name, sizeof(name));
        if (!name[0]) snprintf(name, sizeof(name), "%s", tag);
        snprintf(page, sizeof(page), "https://github.com/" UPDATES_REPO "/releases/tag/%s", tag);
        /* gli allegati della release stanno fra il suo tag_name e quello successivo */
        const char *a = tag_at;
        char link[400];
        while ((a = json_string(a, next, "browser_download_url", link, sizeof(link)))) {
            size_t n = strlen(link);
            if (n > 4 && !strcasecmp(link + n - 4, ".apk")) { snprintf(apk, sizeof(apk), "%s", link); break; }
        }
        if (!found) {
            snprintf(first_name, sizeof(first_name), "%s", name);
            snprintf(first_page, sizeof(first_page), "%s", page);
            snprintf(first_apk, sizeof(first_apk), "%s", apk);
            found = 1;
        }
        char version[32];
        if ((extract_version(tag, version, sizeof(version)) || extract_version(name, version, sizeof(version))) &&
            (!best_version[0] || compare_versions(version, best_version) > 0)) {
            snprintf(best_version, sizeof(best_version), "%s", version);
            snprintf(best_name, sizeof(best_name), "%s", name);
            snprintf(best_page, sizeof(best_page), "%s", page);
            snprintf(best_apk, sizeof(best_apk), "%s", apk);
        }
        if (!next) break;
        p = next;
    }
    free(json);

    pthread_mutex_lock(&lock);
    UpdateState state;
    if (!found) state = UPD_NONE;
    else if (best_version[0]) {
        snprintf(info.version, sizeof(info.version), "%s", best_version);
        snprintf(info.name, sizeof(info.name), "%s", best_name);
        snprintf(info.page, sizeof(info.page), "%s", best_page);
        snprintf(info.apk, sizeof(info.apk), "%s", best_apk);
        state = compare_versions(best_version, installed) > 0 ? UPD_AVAILABLE : UPD_LATEST;
    } else {
        info.version[0] = 0;
        snprintf(info.name, sizeof(info.name), "%s", first_name);
        snprintf(info.page, sizeof(info.page), "%s", first_page);
        snprintf(info.apk, sizeof(info.apk), "%s", first_apk);
        state = UPD_UNKNOWN;
    }
    pthread_mutex_unlock(&lock);
    finish(state);
    return NULL;
}

void updates_check(void) {
    pthread_mutex_lock(&lock);
    if (running) { pthread_mutex_unlock(&lock); return; }
    running = 1;
    info.state = UPD_CHECKING;
    pthread_mutex_unlock(&lock);
    pthread_t thread;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&thread, &attr, worker, NULL) != 0) finish(UPD_ERROR);
    pthread_attr_destroy(&attr);
}
