#include "media.h"
#include "platform.h"

#include <android/imagedecoder.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaMuxer.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static void say(char *message, size_t size, const char *text) {
    if (message && size) snprintf(message, size, "%s", text);
}

void media_base_name(const char *name, char *out, size_t out_size) {
    snprintf(out, out_size, "%s", name && *name ? name : "cronotools");
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = '\0';
    for (char *p = out; *p; ++p)
        if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' || *p == '?' || *p == '"' || *p == '<' || *p == '>' || *p == '|') *p = '_';
}

void media_format_size(unsigned long long bytes, char *out, size_t out_size) {
    if (bytes > 1048576ULL) snprintf(out, out_size, "%.1f MB", bytes / 1048576.0);
    else snprintf(out, out_size, "%llu KB", bytes / 1024 ? (bytes + 512) / 1024 : 1ULL);
    for (char *p = out; *p; ++p) if (*p == '.') *p = ',';
}

int media_decode_image(const char *uri, int max_side, Image *out, int *orig_w, int *orig_h,
                       char *message, size_t message_size) {
    memset(out, 0, sizeof(*out));
    int fd = platform_open_fd(uri);
    if (fd < 0) { say(message, message_size, "Impossibile aprire l’immagine."); return 0; }
    AImageDecoder *decoder = NULL;
    int ok = 0;
    if (AImageDecoder_createFromFd(fd, &decoder) != ANDROID_IMAGE_DECODER_SUCCESS || !decoder) {
        say(message, message_size, "Formato immagine non supportato.");
        close(fd);
        return 0;
    }
    AImageDecoder_setAndroidBitmapFormat(decoder, ANDROID_BITMAP_FORMAT_RGBA_8888);
    AImageDecoder_setUnpremultipliedRequired(decoder, true);
    const AImageDecoderHeaderInfo *info = AImageDecoder_getHeaderInfo(decoder);
    int w = AImageDecoderHeaderInfo_getWidth(info), h = AImageDecoderHeaderInfo_getHeight(info);
    if (orig_w) *orig_w = w;
    if (orig_h) *orig_h = h;
    int m = w > h ? w : h;
    if (max_side > 0 && m > max_side) {
        float k = (float)max_side / m;
        int tw = (int)lroundf(w * k), th = (int)lroundf(h * k);
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
        if (AImageDecoder_setTargetSize(decoder, tw, th) == ANDROID_IMAGE_DECODER_SUCCESS) { w = tw; h = th; }
    }
    size_t stride = AImageDecoder_getMinimumStride(decoder);
    if (img_alloc(out, w, h) && stride == (size_t)w * 4) {
        ok = AImageDecoder_decodeImage(decoder, out->px, stride, stride * h) == ANDROID_IMAGE_DECODER_SUCCESS;
    } else if (out->px) {
        unsigned char *tmp = malloc(stride * h);
        if (tmp && AImageDecoder_decodeImage(decoder, tmp, stride, stride * h) == ANDROID_IMAGE_DECODER_SUCCESS) {
            for (int y = 0; y < h; ++y) memcpy(out->px + (size_t)y * w * 4, tmp + (size_t)y * stride, (size_t)w * 4);
            ok = 1;
        }
        free(tmp);
    }
    AImageDecoder_delete(decoder);
    close(fd);
    if (!ok) {
        img_free(out);
        say(message, message_size, "Non è stato possibile leggere l’immagine.");
    }
    return ok;
}

const char *media_extension(int format) {
    switch (format) {
    case SAVE_JPG: return "jpg";
    case SAVE_WEBP: return "webp";
    case SAVE_PDF: return "pdf";
    default: return "png";
    }
}

static const char *mime_of(int format) {
    switch (format) {
    case SAVE_JPG: return "image/jpeg";
    case SAVE_WEBP: return "image/webp";
    case SAVE_PDF: return "application/pdf";
    default: return "image/png";
    }
}

long media_save_image(const Image *img, int format, const char *base_name, char *message, size_t message_size) {
    unsigned char *data = NULL;
    size_t size = 0;
    int ok = format == SAVE_PDF ? platform_encode_pdf(img->px, img->w, img->h, &data, &size)
                                : platform_encode_image(img->px, img->w, img->h, format, 92, &data, &size);
    if (!ok) {
        say(message, message_size, "Codifica dell’immagine non riuscita.");
        return -1;
    }
    char name[200];
    snprintf(name, sizeof(name), "%s.%s", base_name, media_extension(format));
    ok = platform_save_download(name, mime_of(format), data, size, message, message_size);
    free(data);
    return ok ? (long)size : -1;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

char *media_data_url(const Image *img, int jpeg) {
    unsigned char *data = NULL;
    size_t size = 0;
    if (!platform_encode_image(img->px, img->w, img->h, jpeg ? 1 : 0, 92, &data, &size)) return NULL;
    const char *prefix = jpeg ? "data:image/jpeg;base64," : "data:image/png;base64,";
    size_t plen = strlen(prefix), out_len = plen + (size + 2) / 3 * 4;
    char *out = malloc(out_len + 1);
    if (!out) { free(data); return NULL; }
    memcpy(out, prefix, plen);
    char *o = out + plen;
    for (size_t i = 0; i < size; i += 3) {
        unsigned v = (unsigned)data[i] << 16 | (i + 1 < size ? (unsigned)data[i + 1] << 8 : 0) | (i + 2 < size ? data[i + 2] : 0);
        *o++ = B64[(v >> 18) & 63];
        *o++ = B64[(v >> 12) & 63];
        *o++ = i + 1 < size ? B64[(v >> 6) & 63] : '=';
        *o++ = i + 2 < size ? B64[v & 63] : '=';
    }
    *o = '\0';
    free(data);
    return out;
}

/* Copia un file locale in Download/CronoTools passando da un descrittore MediaStore. */
static int publish_file(const char *path, const char *name, const char *mime, char *message, size_t message_size) {
    JNIEnv *env = platform_env();
    if (!env || (*env)->PushLocalFrame(env, 32) != 0) return 0;
    int ok = 0, out_fd = -1;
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
    jobject activity_ctx = platform_activity();
    jobject resolver = NULL;
    if (activity_ctx) {
        jclass cc = (*env)->GetObjectClass(env, activity_ctx);
        jmethodID get = (*env)->GetMethodID(env, cc, "getContentResolver", "()Landroid/content/ContentResolver;");
        resolver = (*env)->CallObjectMethod(env, activity_ctx, get);
        if (platform_jni_check()) resolver = NULL;
    }
    jobject item = NULL;
    if (base && resolver) {
        jclass rc = (*env)->GetObjectClass(env, resolver);
        jmethodID insert = (*env)->GetMethodID(env, rc, "insert", "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;");
        item = (*env)->CallObjectMethod(env, resolver, insert, base, values);
        if (platform_jni_check()) item = NULL;
        if (item) {
            jmethodID open_fd = (*env)->GetMethodID(env, rc, "openFileDescriptor",
                "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;");
            jobject pfd = (*env)->CallObjectMethod(env, resolver, open_fd, item, (*env)->NewStringUTF(env, "w"));
            if (!platform_jni_check() && pfd) {
                jclass pc = (*env)->GetObjectClass(env, pfd);
                out_fd = (*env)->CallIntMethod(env, pfd, (*env)->GetMethodID(env, pc, "detachFd", "()I"));
                if (platform_jni_check()) out_fd = -1;
            }
        }
    }
    if (out_fd >= 0) {
        int in_fd = open(path, O_RDONLY | O_CLOEXEC);
        ok = in_fd >= 0;
        static char buffer[1 << 16];
        while (ok) {
            ssize_t n = read(in_fd, buffer, sizeof(buffer));
            if (n < 0) { ok = 0; break; }
            if (n == 0) break;
            for (ssize_t done = 0; done < n;) {
                ssize_t w = write(out_fd, buffer + done, (size_t)(n - done));
                if (w <= 0) { ok = 0; break; }
                done += w;
            }
        }
        if (in_fd >= 0) close(in_fd);
        if (close(out_fd) != 0) ok = 0;
    }
    if (!ok && item && resolver) {
        jclass rc = (*env)->GetObjectClass(env, resolver);
        jmethodID del = (*env)->GetMethodID(env, rc, "delete", "(Landroid/net/Uri;Ljava/lang/String;[Ljava/lang/String;)I");
        (*env)->CallIntMethod(env, resolver, del, item, NULL, NULL);
        platform_jni_check();
    }
    if (message && message_size)
        snprintf(message, message_size, ok ? "Salvato in Download/CronoTools: %s" : "Impossibile salvare %s in Download.", name);
    (*env)->PopLocalFrame(env, NULL);
    return ok;
}

#define MAX_TRACKS 8
#define SAMPLE_CAP (8 * 1024 * 1024)

int media_trim_video(const char *uri, const char *base_name, double start_s, double end_s,
                     char *message, size_t message_size) {
    if (!(end_s > start_s) || start_s < 0) { say(message, message_size, "La fine deve venire dopo l’inizio."); return 0; }
    int64_t start_us = (int64_t)(start_s * 1e6), end_us = (int64_t)(end_s * 1e6);
    int input_fd = platform_open_fd(uri);
    struct stat st;
    if (input_fd < 0 || fstat(input_fd, &st) != 0) {
        if (input_fd >= 0) close(input_fd);
        say(message, message_size, "Impossibile aprire il video.");
        return 0;
    }
    char path[700];
    snprintf(path, sizeof(path), "%s/clip-%ld.mp4", platform_data_dir(), (long)time(NULL));
    int output_fd = open(path, O_CREAT | O_TRUNC | O_RDWR | O_CLOEXEC, 0600);
    if (output_fd < 0) {
        close(input_fd);
        say(message, message_size, "Impossibile creare il video tagliato.");
        return 0;
    }
    AMediaExtractor *extractor = AMediaExtractor_new();
    AMediaMuxer *muxer = NULL;
    uint8_t *sample = NULL;
    int started = 0, ok = 0, video_tracks = 0, written = 0;
    int map[MAX_TRACKS], finished[MAX_TRACKS], selected = 0, nfinished = 0;
    for (int i = 0; i < MAX_TRACKS; ++i) { map[i] = -1; finished[i] = 0; }
    if (!extractor || AMediaExtractor_setDataSourceFd(extractor, input_fd, 0, st.st_size) != AMEDIA_OK) goto done;
    muxer = AMediaMuxer_new(output_fd, AMEDIAMUXER_OUTPUT_FORMAT_MPEG_4);
    if (!muxer) goto done;
    size_t tracks = AMediaExtractor_getTrackCount(extractor);
    if (tracks > MAX_TRACKS) tracks = MAX_TRACKS;
    for (size_t i = 0; i < tracks; ++i) {
        AMediaFormat *format = AMediaExtractor_getTrackFormat(extractor, i);
        const char *mime = NULL;
        if (!format) continue;
        if (AMediaFormat_getString(format, AMEDIAFORMAT_KEY_MIME, &mime) && mime &&
            (strncmp(mime, "video/", 6) == 0 || strncmp(mime, "audio/", 6) == 0)) {
            int32_t rotation = 0;
            if (strncmp(mime, "video/", 6) == 0 && AMediaFormat_getInt32(format, "rotation-degrees", &rotation))
                AMediaMuxer_setOrientationHint(muxer, rotation);
            ssize_t t = AMediaMuxer_addTrack(muxer, format);
            if (t >= 0 && AMediaExtractor_selectTrack(extractor, i) == AMEDIA_OK) {
                map[i] = (int)t;
                selected++;
                if (strncmp(mime, "video/", 6) == 0) video_tracks++;
            }
        }
        AMediaFormat_delete(format);
    }
    if (!video_tracks || AMediaMuxer_start(muxer) != AMEDIA_OK) goto done;
    started = 1;
    if (AMediaExtractor_seekTo(extractor, start_us, AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC) != AMEDIA_OK) goto done;
    sample = malloc(SAMPLE_CAP);
    if (!sample) goto done;
    int64_t base = -1;
    for (;;) {
        ssize_t size = AMediaExtractor_readSampleData(extractor, sample, SAMPLE_CAP);
        if (size < 0) break;
        int track = AMediaExtractor_getSampleTrackIndex(extractor);
        int64_t pts = AMediaExtractor_getSampleTime(extractor);
        if (track < 0 || track >= MAX_TRACKS || map[track] < 0 || pts < 0) {
            if (!AMediaExtractor_advance(extractor)) break;
            continue;
        }
        if (pts > end_us) {
            if (!finished[track]) {
                finished[track] = 1;
                AMediaExtractor_unselectTrack(extractor, (size_t)track);
                if (++nfinished >= selected) break;
            }
            if (!AMediaExtractor_advance(extractor)) break;
            continue;
        }
        if (base < 0) base = pts;
        AMediaCodecBufferInfo info;
        info.offset = 0;
        info.size = (int32_t)size;
        info.presentationTimeUs = pts - base < 0 ? 0 : pts - base;
        info.flags = AMediaExtractor_getSampleFlags(extractor) & 1;
        if (AMediaMuxer_writeSampleData(muxer, (size_t)map[track], sample, &info) != AMEDIA_OK) goto done;
        written++;
        if (!AMediaExtractor_advance(extractor)) break;
    }
    ok = written > 0;
done:
    free(sample);
    if (started && AMediaMuxer_stop(muxer) != AMEDIA_OK) ok = 0;
    if (muxer) AMediaMuxer_delete(muxer);
    if (extractor) AMediaExtractor_delete(extractor);
    close(input_fd);
    if (close(output_fd) != 0) ok = 0;
    if (!ok) {
        unlink(path);
        say(message, message_size, "Taglio non riuscito: formato o intervallo non supportato.");
        return 0;
    }
    char name[220];
    snprintf(name, sizeof(name), "%s-clip.mp4", base_name);
    ok = publish_file(path, name, "video/mp4", message, message_size);
    unlink(path);
    return ok;
}
