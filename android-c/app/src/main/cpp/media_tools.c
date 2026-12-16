#include "media_tools.h"

#include <android/imagedecoder.h>
#include <android/bitmap.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>
#include <media/NdkMediaMuxer.h>
#include <jni.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#define MAX_IMAGE_PIXELS 25000000u
#define VIDEO_SAMPLE_CAP (16u * 1024u * 1024u)
#define MAX_TRACKS 32

static JavaVM *media_vm;
static jobject media_activity;
static char output_directory[CT_MEDIA_PATH_SIZE];

static int fail(char *message, size_t size, const char *text) {
    if (message && size) snprintf(message, size, "%s", text);
    return 0;
}

static JNIEnv *get_env(int *attached) {
    JNIEnv *env = NULL;
    *attached = 0;
    if (!media_vm) return NULL;
    jint result = (*media_vm)->GetEnv(media_vm, (void **)&env, JNI_VERSION_1_6);
    if (result == JNI_EDETACHED) {
        if ((*media_vm)->AttachCurrentThread(media_vm, &env, NULL) != JNI_OK) return NULL;
        *attached = 1;
    } else if (result != JNI_OK) return NULL;
    return env;
}

static void release_env(int attached) {
    if (attached && media_vm) (*media_vm)->DetachCurrentThread(media_vm);
}

void ct_media_init(ANativeActivity *activity) {
    if (!activity) return;
    media_vm = activity->vm;
    int attached;
    JNIEnv *env = get_env(&attached);
    if (env) {
        if (media_activity) (*env)->DeleteGlobalRef(env, media_activity);
        media_activity = (*env)->NewGlobalRef(env, activity->clazz);
        release_env(attached);
    }
    const char *base = activity->internalDataPath;
    if (!base || !*base) base = activity->externalDataPath;
    if (base) snprintf(output_directory, sizeof(output_directory), "%s", base);
}

static int permission_granted(int video, char *message, size_t message_size) {
    int attached;
    JNIEnv *env = get_env(&attached);
    if (!env || !media_activity) return fail(message, message_size, "Servono i permessi per accedere ai file multimediali.");
    jclass activity_class = (*env)->GetObjectClass(env, media_activity);
    jmethodID check = activity_class ? (*env)->GetMethodID(env, activity_class, "checkSelfPermission", "(Ljava/lang/String;)I") : NULL;
    jmethodID request = activity_class ? (*env)->GetMethodID(env, activity_class, "requestPermissions", "([Ljava/lang/String;I)V") : NULL;
    jclass string_class = (*env)->FindClass(env, "java/lang/String");
    jstring permission = (*env)->NewStringUTF(env, video ? "android.permission.READ_MEDIA_VIDEO" : "android.permission.READ_MEDIA_IMAGES");
    jint status = -1;
    if (check && permission) status = (*env)->CallIntMethod(env, media_activity, check, permission);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); status = -1; }
    if (status == 0) {
        if (permission) (*env)->DeleteLocalRef(env, permission);
        if (string_class) (*env)->DeleteLocalRef(env, string_class);
        if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
        release_env(attached);
        return 1;
    }

    int sdk = 0;
    jclass version = (*env)->FindClass(env, "android/os/Build$VERSION");
    jfieldID sdk_field = version ? (*env)->GetStaticFieldID(env, version, "SDK_INT", "I") : NULL;
    if (sdk_field) sdk = (*env)->GetStaticIntField(env, version, sdk_field);
    jstring legacy_permission = (*env)->NewStringUTF(env, "android.permission.READ_EXTERNAL_STORAGE");
    if (sdk >= 34 && check) {
        jstring selected_permission = (*env)->NewStringUTF(env, "android.permission.READ_MEDIA_VISUAL_USER_SELECTED");
        if (selected_permission) {
            status = (*env)->CallIntMethod(env, media_activity, check, selected_permission);
            if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); status = -1; }
            if (status == 0) {
                (*env)->DeleteLocalRef(env, selected_permission);
                if (version) (*env)->DeleteLocalRef(env, version);
                if (legacy_permission) (*env)->DeleteLocalRef(env, legacy_permission);
                if (permission) (*env)->DeleteLocalRef(env, permission);
                if (string_class) (*env)->DeleteLocalRef(env, string_class);
                if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
                release_env(attached);
                return 1;
            }
            (*env)->DeleteLocalRef(env, selected_permission);
        }
    }
    if (sdk < 33 && check && legacy_permission) {
        status = (*env)->CallIntMethod(env, media_activity, check, legacy_permission);
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); status = -1; }
        if (status == 0) {
            (*env)->DeleteLocalRef(env, legacy_permission);
            if (version) (*env)->DeleteLocalRef(env, version);
            if (permission) (*env)->DeleteLocalRef(env, permission);
            if (string_class) (*env)->DeleteLocalRef(env, string_class);
            if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
            release_env(attached);
            return 1;
        }
    }

    if (request && string_class) {
        jsize count = sdk < 33 ? 1 : (sdk == 33 ? 1 : 2);
        jobjectArray requested = (*env)->NewObjectArray(env, count, string_class, NULL);
        if (requested) {
            if (sdk < 33) (*env)->SetObjectArrayElement(env, requested, 0, legacy_permission);
            else {
                (*env)->SetObjectArrayElement(env, requested, 0, permission);
                if (sdk >= 34) {
                    jstring second = (*env)->NewStringUTF(env, "android.permission.READ_MEDIA_VISUAL_USER_SELECTED");
                    (*env)->SetObjectArrayElement(env, requested, 1, second);
                    if (second) (*env)->DeleteLocalRef(env, second);
                }
            }
            (*env)->CallVoidMethod(env, media_activity, request, requested, 7102);
            (*env)->DeleteLocalRef(env, requested);
        }
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        fail(message, message_size, "Impossibile richiedere i permessi Android.");
    } else {
        fail(message, message_size, "Concedi l'accesso a foto o video, poi tocca di nuovo la categoria.");
    }
    if (legacy_permission) (*env)->DeleteLocalRef(env, legacy_permission);
    if (version) (*env)->DeleteLocalRef(env, version);
    if (permission) (*env)->DeleteLocalRef(env, permission);
    if (string_class) (*env)->DeleteLocalRef(env, string_class);
    if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
    release_env(attached);
    return 0;
}

static int query_media_store(int video, CtMediaFile *files, int capacity, char *message, size_t message_size) {
    int attached;
    JNIEnv *env = get_env(&attached);
    if (!env || !media_activity) return fail(message, message_size, "Impossibile accedere alla raccolta multimediale Android.");
    jobject resolver = NULL, cursor = NULL, base_uri = NULL, projection = NULL;
    jclass activity_class = (*env)->GetObjectClass(env, media_activity);
    jmethodID get_resolver = activity_class ? (*env)->GetMethodID(env, activity_class, "getContentResolver", "()Landroid/content/ContentResolver;") : NULL;
    if (get_resolver) resolver = (*env)->CallObjectMethod(env, media_activity, get_resolver);
    jclass media_class = (*env)->FindClass(env, video ? "android/provider/MediaStore$Video$Media" : "android/provider/MediaStore$Images$Media");
    jfieldID uri_field = media_class ? (*env)->GetStaticFieldID(env, media_class, "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;") : NULL;
    if (uri_field) base_uri = (*env)->GetStaticObjectField(env, media_class, uri_field);
    jclass string_class = (*env)->FindClass(env, "java/lang/String");
    if (string_class) projection = (*env)->NewObjectArray(env, 3, string_class, NULL);
    const char *columns[] = {"_id", "_display_name", "_size"};
    if (projection && string_class) {
        for (int i = 0; i < 3; ++i) {
            jstring column = (*env)->NewStringUTF(env, columns[i]);
            (*env)->SetObjectArrayElement(env, projection, i, column);
            if (column) (*env)->DeleteLocalRef(env, column);
        }
    }
    jclass resolver_class = resolver ? (*env)->GetObjectClass(env, resolver) : NULL;
    jmethodID query = resolver_class ? (*env)->GetMethodID(env, resolver_class, "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;") : NULL;
    jstring sort_order = (*env)->NewStringUTF(env, "date_modified DESC");
    if (query && base_uri && projection && sort_order)
        cursor = (*env)->CallObjectMethod(env, resolver, query, base_uri, projection, NULL, NULL, sort_order);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        cursor = NULL;
    }
    int count = 0;
    if (cursor) {
        jclass cursor_class = (*env)->GetObjectClass(env, cursor);
        jmethodID index_for = cursor_class ? (*env)->GetMethodID(env, cursor_class, "getColumnIndexOrThrow", "(Ljava/lang/String;)I") : NULL;
        jmethodID move_next = cursor_class ? (*env)->GetMethodID(env, cursor_class, "moveToNext", "()Z") : NULL;
        jmethodID get_long = cursor_class ? (*env)->GetMethodID(env, cursor_class, "getLong", "(I)J") : NULL;
        jmethodID get_string = cursor_class ? (*env)->GetMethodID(env, cursor_class, "getString", "(I)Ljava/lang/String;") : NULL;
        jmethodID close_cursor = cursor_class ? (*env)->GetMethodID(env, cursor_class, "close", "()V") : NULL;
        jint id_column = -1, name_column = -1, size_column = -1;
        if (index_for) {
            jstring value = (*env)->NewStringUTF(env, "_id");
            id_column = (*env)->CallIntMethod(env, cursor, index_for, value);
            (*env)->DeleteLocalRef(env, value);
            value = (*env)->NewStringUTF(env, "_display_name");
            name_column = (*env)->CallIntMethod(env, cursor, index_for, value);
            (*env)->DeleteLocalRef(env, value);
            value = (*env)->NewStringUTF(env, "_size");
            size_column = (*env)->CallIntMethod(env, cursor, index_for, value);
            (*env)->DeleteLocalRef(env, value);
            if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); move_next = NULL; }
        }
        jclass content_uris = (*env)->FindClass(env, "android/content/ContentUris");
        jmethodID append_id = content_uris ? (*env)->GetStaticMethodID(env, content_uris, "withAppendedId",
            "(Landroid/net/Uri;J)Landroid/net/Uri;") : NULL;
        jclass uri_class = (*env)->FindClass(env, "android/net/Uri");
        jmethodID uri_string = uri_class ? (*env)->GetMethodID(env, uri_class, "toString", "()Ljava/lang/String;") : NULL;
        while (move_next && get_long && get_string && append_id && uri_string &&
               (*env)->CallBooleanMethod(env, cursor, move_next) && count < capacity) {
            jlong id = (*env)->CallLongMethod(env, cursor, get_long, id_column);
            jstring name = (jstring)(*env)->CallObjectMethod(env, cursor, get_string, name_column);
            jlong bytes = (*env)->CallLongMethod(env, cursor, get_long, size_column);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                if (name) (*env)->DeleteLocalRef(env, name);
                break;
            }
            jobject item_uri = (*env)->CallStaticObjectMethod(env, content_uris, append_id, base_uri, id);
            jstring uri_text = item_uri ? (jstring)(*env)->CallObjectMethod(env, item_uri, uri_string) : NULL;
            const char *name_chars = name ? (*env)->GetStringUTFChars(env, name, NULL) : NULL;
            const char *uri_chars = uri_text ? (*env)->GetStringUTFChars(env, uri_text, NULL) : NULL;
            if (name_chars && uri_chars) {
                snprintf(files[count].name, sizeof(files[count].name), "%s", name_chars);
                snprintf(files[count].path, sizeof(files[count].path), "%s", uri_chars);
                files[count].bytes = bytes > 0 ? (unsigned long long)bytes : 0;
                count++;
            }
            if (name_chars) (*env)->ReleaseStringUTFChars(env, name, name_chars);
            if (uri_chars) (*env)->ReleaseStringUTFChars(env, uri_text, uri_chars);
            if (name) (*env)->DeleteLocalRef(env, name);
            if (uri_text) (*env)->DeleteLocalRef(env, uri_text);
            if (item_uri) (*env)->DeleteLocalRef(env, item_uri);
            if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); break; }
        }
        if (close_cursor) (*env)->CallVoidMethod(env, cursor, close_cursor);
        if (cursor_class) (*env)->DeleteLocalRef(env, cursor_class);
        if (content_uris) (*env)->DeleteLocalRef(env, content_uris);
        if (uri_class) (*env)->DeleteLocalRef(env, uri_class);
    }
    if (cursor) (*env)->DeleteLocalRef(env, cursor);
    if (resolver_class) (*env)->DeleteLocalRef(env, resolver_class);
    if (resolver) (*env)->DeleteLocalRef(env, resolver);
    if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
    if (media_class) (*env)->DeleteLocalRef(env, media_class);
    if (base_uri) (*env)->DeleteLocalRef(env, base_uri);
    if (string_class) (*env)->DeleteLocalRef(env, string_class);
    if (projection) (*env)->DeleteLocalRef(env, projection);
    if (sort_order) (*env)->DeleteLocalRef(env, sort_order);
    if (count == 0) fail(message, message_size, video ?
        "Nessun video disponibile nella raccolta multimediale." :
        "Nessuna immagine disponibile nella raccolta multimediale.");
    release_env(attached);
    return count;
}

int ct_media_scan(int video, CtMediaFile *files, int capacity, char *message, size_t message_size) {
    if (!files || capacity < 1) return fail(message, message_size, "Elenco file non valido.");
    if (!permission_granted(video, message, message_size)) return -1;
    return query_media_store(video, files, capacity, message, message_size);
}

static int open_media_fd(const char *path) {
    if (strncmp(path, "content://", 10) != 0) return open(path, O_RDONLY);
    int attached;
    JNIEnv *env = get_env(&attached);
    if (!env || !media_activity) return -1;
    jclass uri_class = (*env)->FindClass(env, "android/net/Uri");
    jmethodID parse = uri_class ? (*env)->GetStaticMethodID(env, uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;") : NULL;
    jstring uri_string = (*env)->NewStringUTF(env, path);
    jobject uri = parse && uri_string ? (*env)->CallStaticObjectMethod(env, uri_class, parse, uri_string) : NULL;
    jclass activity_class = (*env)->GetObjectClass(env, media_activity);
    jmethodID get_resolver = activity_class ? (*env)->GetMethodID(env, activity_class, "getContentResolver", "()Landroid/content/ContentResolver;") : NULL;
    jobject resolver = get_resolver ? (*env)->CallObjectMethod(env, media_activity, get_resolver) : NULL;
    jclass resolver_class = resolver ? (*env)->GetObjectClass(env, resolver) : NULL;
    jmethodID open_descriptor = resolver_class ? (*env)->GetMethodID(env, resolver_class, "openFileDescriptor",
        "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;") : NULL;
    jstring mode = (*env)->NewStringUTF(env, "r");
    jobject descriptor = open_descriptor && uri && mode ?
        (*env)->CallObjectMethod(env, resolver, open_descriptor, uri, mode) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); descriptor = NULL; }
    jclass descriptor_class = descriptor ? (*env)->GetObjectClass(env, descriptor) : NULL;
    jmethodID get_fd = descriptor_class ? (*env)->GetMethodID(env, descriptor_class, "getFd", "()I") : NULL;
    jint borrowed_fd = get_fd ? (*env)->CallIntMethod(env, descriptor, get_fd) : -1;
    int fd = borrowed_fd >= 0 ? dup(borrowed_fd) : -1;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); fd = -1; }
    if (descriptor) {
        jmethodID close_descriptor = descriptor_class ? (*env)->GetMethodID(env, descriptor_class, "close", "()V") : NULL;
        if (close_descriptor) (*env)->CallVoidMethod(env, descriptor, close_descriptor);
    }
    if (descriptor_class) (*env)->DeleteLocalRef(env, descriptor_class);
    if (descriptor) (*env)->DeleteLocalRef(env, descriptor);
    if (mode) (*env)->DeleteLocalRef(env, mode);
    if (resolver_class) (*env)->DeleteLocalRef(env, resolver_class);
    if (resolver) (*env)->DeleteLocalRef(env, resolver);
    if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
    if (uri) (*env)->DeleteLocalRef(env, uri);
    if (uri_string) (*env)->DeleteLocalRef(env, uri_string);
    if (uri_class) (*env)->DeleteLocalRef(env, uri_class);
    release_env(attached);
    return fd;
}

static void put_be32(unsigned char *p, uint32_t value) {
    p[0] = (unsigned char)(value >> 24); p[1] = (unsigned char)(value >> 16);
    p[2] = (unsigned char)(value >> 8); p[3] = (unsigned char)value;
}

static int png_chunk(FILE *file, const char type[4], const unsigned char *data, uint32_t length) {
    unsigned char size[4];
    put_be32(size, length);
    if (fwrite(size, 1, 4, file) != 4 || fwrite(type, 1, 4, file) != 4 ||
        (length && fwrite(data, 1, length, file) != length)) return 0;
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, (const Bytef *)type, 4);
    if (length) crc = crc32(crc, data, length);
    put_be32(size, (uint32_t)crc);
    return fwrite(size, 1, 4, file) == 4;
}

static int write_png(const char *path, const unsigned char *rgba, int width, int height) {
    if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4) return 0;
    size_t row_size = (size_t)width * 4;
    if (row_size + 1 > SIZE_MAX / (size_t)height) return 0;
    size_t raw_size = (row_size + 1) * (size_t)height;
    unsigned char *raw = malloc(raw_size);
    if (!raw) return 0;
    for (int y = 0; y < height; ++y) {
        unsigned char *row = raw + (row_size + 1) * (size_t)y;
        row[0] = 0;
        memcpy(row + 1, rgba + row_size * (size_t)y, row_size);
    }
    uLongf compressed_size = compressBound((uLong)raw_size);
    unsigned char *compressed = malloc(compressed_size);
    if (!compressed) { free(raw); return 0; }
    int compressed_ok = compress2(compressed, &compressed_size, raw, (uLong)raw_size, Z_BEST_SPEED) == Z_OK;
    free(raw);
    if (!compressed_ok || compressed_size > UINT32_MAX) { free(compressed); return 0; }

    FILE *file = fopen(path, "wb");
    if (!file) { free(compressed); return 0; }
    static const unsigned char signature[8] = {137,80,78,71,13,10,26,10};
    unsigned char header[13];
    put_be32(header, (uint32_t)width); put_be32(header + 4, (uint32_t)height);
    header[8] = 8; header[9] = 6; header[10] = 0; header[11] = 0; header[12] = 0;
    int okay = fwrite(signature, 1, sizeof(signature), file) == sizeof(signature) &&
        png_chunk(file, "IHDR", header, sizeof(header)) &&
        png_chunk(file, "IDAT", compressed, (uint32_t)compressed_size) &&
        png_chunk(file, "IEND", NULL, 0);
    if (fclose(file) != 0) okay = 0;
    free(compressed);
    if (!okay) unlink(path);
    return okay;
}

static int output_path(char *path, size_t size, const char *kind, const char *extension) {
    static unsigned long sequence;
    if (!output_directory[0]) return 0;
    int n = snprintf(path, size, "%s/cronotools-%s-%lld-%lu.%s", output_directory, kind,
                     (long long)time(NULL), ++sequence, extension);
    return n >= 0 && (size_t)n < size;
}

static int publish_file(const char *path, const char *mime, char *uri_result, size_t result_size) {
    int attached;
    JNIEnv *env = get_env(&attached);
    if (!env || !media_activity) return 0;
    int okay = 0;
    jobject resolver = NULL, values = NULL, base_uri = NULL, item_uri = NULL, stream = NULL;
    jclass values_class = (*env)->FindClass(env, "android/content/ContentValues");
    jmethodID values_constructor = values_class ? (*env)->GetMethodID(env, values_class, "<init>", "()V") : NULL;
    if (values_constructor) values = (*env)->NewObject(env, values_class, values_constructor);
    jmethodID put = values_class ? (*env)->GetMethodID(env, values_class, "put",
        "(Ljava/lang/String;Ljava/lang/String;)V") : NULL;
    const char *filename = strrchr(path, '/');
    filename = filename ? filename + 1 : path;
    const char *keys[] = {"_display_name", "mime_type", "relative_path"};
    const char *values_text[] = {filename, mime, "Download/CronoTools"};
    if (put && values) {
        for (int i = 0; i < 3; ++i) {
            jstring key = (*env)->NewStringUTF(env, keys[i]);
            jstring value = (*env)->NewStringUTF(env, values_text[i]);
            (*env)->CallVoidMethod(env, values, put, key, value);
            if (key) (*env)->DeleteLocalRef(env, key);
            if (value) (*env)->DeleteLocalRef(env, value);
        }
    }
    jclass activity_class = (*env)->GetObjectClass(env, media_activity);
    jmethodID get_resolver = activity_class ? (*env)->GetMethodID(env, activity_class, "getContentResolver", "()Landroid/content/ContentResolver;") : NULL;
    if (get_resolver) resolver = (*env)->CallObjectMethod(env, media_activity, get_resolver);
    jclass downloads_class = (*env)->FindClass(env, "android/provider/MediaStore$Downloads");
    jfieldID downloads_uri = downloads_class ? (*env)->GetStaticFieldID(env, downloads_class, "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;") : NULL;
    if (downloads_uri) base_uri = (*env)->GetStaticObjectField(env, downloads_class, downloads_uri);
    jclass resolver_class = resolver ? (*env)->GetObjectClass(env, resolver) : NULL;
    jmethodID insert = resolver_class ? (*env)->GetMethodID(env, resolver_class, "insert",
        "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;") : NULL;
    if (insert && base_uri && values) item_uri = (*env)->CallObjectMethod(env, resolver, insert, base_uri, values);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); item_uri = NULL; }
    jmethodID open_stream = resolver_class ? (*env)->GetMethodID(env, resolver_class, "openOutputStream",
        "(Landroid/net/Uri;)Ljava/io/OutputStream;") : NULL;
    if (open_stream && item_uri) stream = (*env)->CallObjectMethod(env, resolver, open_stream, item_uri);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); stream = NULL; }
    jclass stream_class = stream ? (*env)->GetObjectClass(env, stream) : NULL;
    jmethodID write = stream_class ? (*env)->GetMethodID(env, stream_class, "write", "([BII)V") : NULL;
    jmethodID flush = stream_class ? (*env)->GetMethodID(env, stream_class, "flush", "()V") : NULL;
    jmethodID close = stream_class ? (*env)->GetMethodID(env, stream_class, "close", "()V") : NULL;
    FILE *file = stream && write ? fopen(path, "rb") : NULL;
    jbyteArray chunk = file ? (*env)->NewByteArray(env, 16384) : NULL;
    unsigned char buffer[16384];
    okay = file != NULL && chunk != NULL;
    while (okay) {
        size_t count = fread(buffer, 1, sizeof(buffer), file);
        if (count) {
            (*env)->SetByteArrayRegion(env, chunk, 0, (jsize)count, (const jbyte *)buffer);
            (*env)->CallVoidMethod(env, stream, write, chunk, 0, (jint)count);
            if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); okay = 0; }
        }
        if (count < sizeof(buffer)) {
            if (ferror(file)) okay = 0;
            break;
        }
    }
    if (file) fclose(file);
    if (okay && flush) {
        (*env)->CallVoidMethod(env, stream, flush);
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); okay = 0; }
    }
    if (stream && close) {
        (*env)->CallVoidMethod(env, stream, close);
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); okay = 0; }
    }
    if (okay && item_uri) {
        jclass uri_class = (*env)->GetObjectClass(env, item_uri);
        jmethodID to_string = uri_class ? (*env)->GetMethodID(env, uri_class, "toString", "()Ljava/lang/String;") : NULL;
        jstring uri_string = to_string ? (jstring)(*env)->CallObjectMethod(env, item_uri, to_string) : NULL;
        const char *uri_chars = uri_string ? (*env)->GetStringUTFChars(env, uri_string, NULL) : NULL;
        if (uri_chars && result_size) snprintf(uri_result, result_size, "%s", uri_chars);
        okay = uri_chars != NULL;
        if (uri_chars) (*env)->ReleaseStringUTFChars(env, uri_string, uri_chars);
        if (uri_string) (*env)->DeleteLocalRef(env, uri_string);
        if (uri_class) (*env)->DeleteLocalRef(env, uri_class);
    }
    if (!okay && item_uri && resolver_class) {
        jmethodID delete_item = (*env)->GetMethodID(env, resolver_class, "delete",
            "(Landroid/net/Uri;[Ljava/lang/String;[Ljava/lang/String;)I");
        if (delete_item) (*env)->CallIntMethod(env, resolver, delete_item, item_uri, NULL, NULL);
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    }
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); okay = 0; }
    if (chunk) (*env)->DeleteLocalRef(env, chunk);
    if (stream_class) (*env)->DeleteLocalRef(env, stream_class);
    if (stream) (*env)->DeleteLocalRef(env, stream);
    if (resolver_class) (*env)->DeleteLocalRef(env, resolver_class);
    if (item_uri) (*env)->DeleteLocalRef(env, item_uri);
    if (base_uri) (*env)->DeleteLocalRef(env, base_uri);
    if (downloads_class) (*env)->DeleteLocalRef(env, downloads_class);
    if (resolver) (*env)->DeleteLocalRef(env, resolver);
    if (activity_class) (*env)->DeleteLocalRef(env, activity_class);
    if (values) (*env)->DeleteLocalRef(env, values);
    if (values_class) (*env)->DeleteLocalRef(env, values_class);
    release_env(attached);
    return okay;
}

typedef struct { int width; int height; unsigned char *pixels; } Image;

static void free_image(Image *image) { free(image->pixels); memset(image, 0, sizeof(*image)); }

static int decode_image(const char *path, Image *image, char *message, size_t message_size) {
    int fd = open_media_fd(path);
    if (fd < 0) return fail(message, message_size, "Non riesco ad aprire l'immagine selezionata.");
    AImageDecoder *decoder = NULL;
    int status = AImageDecoder_createFromFd(fd, &decoder);
    if (status != ANDROID_IMAGE_DECODER_SUCCESS || !decoder) {
        close(fd);
        return fail(message, message_size, "Formato immagine non supportato o file danneggiato.");
    }
    const AImageDecoderHeaderInfo *header = AImageDecoder_getHeaderInfo(decoder);
    int width = AImageDecoderHeaderInfo_getWidth(header);
    int height = AImageDecoderHeaderInfo_getHeight(header);
    if (width <= 0 || height <= 0 || (uint64_t)width * (uint64_t)height > MAX_IMAGE_PIXELS ||
        AImageDecoder_setAndroidBitmapFormat(decoder, ANDROID_BITMAP_FORMAT_RGBA_8888) != ANDROID_IMAGE_DECODER_SUCCESS) {
        AImageDecoder_delete(decoder); close(fd);
        return fail(message, message_size, "Dimensioni immagine non supportate (massimo 25 megapixel).");
    }
    size_t stride = AImageDecoder_getMinimumStride(decoder);
    if (stride < (size_t)width * 4 || stride > SIZE_MAX / (size_t)height) {
        AImageDecoder_delete(decoder); close(fd);
        return fail(message, message_size, "Layout immagine non valido.");
    }
    unsigned char *pixels = malloc(stride * (size_t)height);
    if (!pixels) { AImageDecoder_delete(decoder); close(fd); return fail(message, message_size, "Memoria insufficiente per decodificare l'immagine."); }
    status = AImageDecoder_decodeImage(decoder, pixels, stride, stride * (size_t)height);
    AImageDecoder_delete(decoder);
    close(fd);
    if (status != ANDROID_IMAGE_DECODER_SUCCESS) { free(pixels); return fail(message, message_size, "Decodifica immagine non riuscita."); }
    if (stride != (size_t)width * 4) {
        unsigned char *tight = malloc((size_t)width * (size_t)height * 4);
        if (!tight) { free(pixels); return fail(message, message_size, "Memoria insufficiente per l'immagine."); }
        for (int y = 0; y < height; ++y) memcpy(tight + (size_t)y * width * 4, pixels + (size_t)y * stride, (size_t)width * 4);
        free(pixels); pixels = tight;
    }
    image->width = width; image->height = height; image->pixels = pixels;
    return 1;
}

static int resize_image(Image *image, int width, int height) {
    if (width <= 0 || height <= 0 || (uint64_t)width * height > MAX_IMAGE_PIXELS) return 0;
    unsigned char *pixels = malloc((size_t)width * (size_t)height * 4);
    if (!pixels) return 0;
    for (int y = 0; y < height; ++y) {
        int source_y = (int)((long long)y * image->height / height);
        for (int x = 0; x < width; ++x) {
            int source_x = (int)((long long)x * image->width / width);
            memcpy(pixels + ((size_t)y * width + x) * 4,
                   image->pixels + ((size_t)source_y * image->width + source_x) * 4, 4);
        }
    }
    free(image->pixels); image->pixels = pixels; image->width = width; image->height = height;
    return 1;
}

static int crop_center(Image *image) {
    int side = image->width < image->height ? image->width : image->height;
    int left = (image->width - side) / 2, top = (image->height - side) / 2;
    unsigned char *pixels = malloc((size_t)side * (size_t)side * 4);
    if (!pixels) return 0;
    for (int y = 0; y < side; ++y)
        memcpy(pixels + (size_t)y * side * 4,
               image->pixels + ((size_t)(top + y) * image->width + left) * 4, (size_t)side * 4);
    free(image->pixels); image->pixels = pixels; image->width = side; image->height = side;
    return 1;
}

static int rotate_image(Image *image) {
    int width = image->height, height = image->width;
    unsigned char *pixels = malloc((size_t)width * (size_t)height * 4);
    if (!pixels) return 0;
    for (int y = 0; y < image->height; ++y)
        for (int x = 0; x < image->width; ++x)
            memcpy(pixels + ((size_t)x * width + (width - 1 - y)) * 4,
                   image->pixels + ((size_t)y * image->width + x) * 4, 4);
    free(image->pixels); image->pixels = pixels; image->width = width; image->height = height;
    return 1;
}

static int mirror_image(Image *image) {
    unsigned char *pixels = malloc((size_t)image->width * (size_t)image->height * 4);
    if (!pixels) return 0;
    for (int y = 0; y < image->height; ++y)
        for (int x = 0; x < image->width; ++x)
            memcpy(pixels + ((size_t)y * image->width + (image->width - 1 - x)) * 4,
                   image->pixels + ((size_t)y * image->width + x) * 4, 4);
    free(image->pixels); image->pixels = pixels;
    return 1;
}

int ct_media_process_image(int operation, const CtMediaFile *file, char *message, size_t message_size) {
    if (!file || operation < 0 || operation > 6) return fail(message, message_size, "Operazione immagine non valida.");
    Image image = {0};
    if (!decode_image(file->path, &image, message, message_size)) return 0;
    int okay = 1;
    if (operation == 1 && (image.width > 1600 || image.height > 1600)) {
        double scale = fmin(1600.0 / image.width, 1600.0 / image.height);
        okay = resize_image(&image, (int)lround(image.width * scale), (int)lround(image.height * scale));
    } else if (operation == 2) okay = crop_center(&image);
    else if (operation == 3) okay = rotate_image(&image);
    else if (operation == 4) okay = mirror_image(&image);
    else if (operation == 5 || operation == 6) {
        size_t count = (size_t)image.width * image.height;
        for (size_t i = 0; i < count; ++i) {
            unsigned char *p = image.pixels + i * 4;
            int r = p[0], g = p[1], b = p[2];
            if (operation == 5) {
                unsigned char gray = (unsigned char)((299 * r + 587 * g + 114 * b) / 1000);
                p[0] = p[1] = p[2] = gray;
            } else {
                p[0] = (unsigned char)fmin(255, .393 * r + .769 * g + .189 * b);
                p[1] = (unsigned char)fmin(255, .349 * r + .686 * g + .168 * b);
                p[2] = (unsigned char)fmin(255, .272 * r + .534 * g + .131 * b);
            }
        }
    }
    if (!okay) { free_image(&image); return fail(message, message_size, "Memoria insufficiente per applicare la modifica."); }
    char path[CT_MEDIA_PATH_SIZE];
    if (!output_path(path, sizeof(path), "image", "png") || !write_png(path, image.pixels, image.width, image.height)) {
        free_image(&image); return fail(message, message_size, "Impossibile salvare il PNG in archivio app.");
    }
    char published_uri[CT_MEDIA_PATH_SIZE];
    if (publish_file(path, "image/png", published_uri, sizeof(published_uri))) {
        unlink(path);
        if (message && message_size) snprintf(message, message_size,
            "PNG salvato in Download/CronoTools (%d x %d). URI: %s", image.width, image.height, published_uri);
    } else if (message && message_size) {
        snprintf(message, message_size, "PNG creato nell'archivio privato dell'app: %s. Non e' stato possibile copiarlo in Download.", path);
    }
    free_image(&image);
    return 1;
}

static int parse_range(const char *input, int64_t *start_us, int64_t *end_us) {
    const char *newline = strchr(input, '\n');
    if (!newline || newline == input) return 0;
    char first[64], second[64];
    size_t length = (size_t)(newline - input);
    if (length >= sizeof(first) || strlen(newline + 1) >= sizeof(second)) return 0;
    memcpy(first, input, length); first[length] = '\0'; snprintf(second, sizeof(second), "%s", newline + 1);
    char *end1, *end2;
    double start = strtod(first, &end1), end = strtod(second, &end2);
    while (*end1 == ' ' || *end1 == '\t' || *end1 == '\r') end1++;
    while (*end2 == ' ' || *end2 == '\t' || *end2 == '\r') end2++;
    if (end1 == first || *end1 || end2 == second || *end2 || !isfinite(start) || !isfinite(end) || start < 0 || end <= start || end > 86400) return 0;
    *start_us = (int64_t)(start * 1000000.0);
    *end_us = (int64_t)(end * 1000000.0);
    return 1;
}

int ct_media_trim_video(const CtMediaFile *file, const char *range, char *message, size_t message_size) {
    if (!file || !range) return fail(message, message_size, "Video o intervallo non valido.");
    int64_t start_us, end_us;
    if (!parse_range(range, &start_us, &end_us)) return fail(message, message_size, "Inserisci inizio e fine in secondi, su due righe; fine deve superare inizio.");
    int input_fd = open_media_fd(file->path);
    struct stat input_info;
    if (input_fd < 0 || fstat(input_fd, &input_info) != 0) { if (input_fd >= 0) close(input_fd); return fail(message, message_size, "Impossibile aprire il video."); }
    char path[CT_MEDIA_PATH_SIZE];
    if (!output_path(path, sizeof(path), "clip", "mp4")) { close(input_fd); return fail(message, message_size, "Percorso output non disponibile."); }
    int output_fd = open(path, O_CREAT | O_TRUNC | O_RDWR, 0600);
    if (output_fd < 0) { close(input_fd); return fail(message, message_size, "Impossibile creare il video ritagliato."); }

    AMediaExtractor *extractor = AMediaExtractor_new();
    AMediaMuxer *muxer = NULL;
    uint8_t *sample = NULL;
    int started = 0, okay = 0, video_tracks = 0, written = 0;
    int track_map[MAX_TRACKS];
    for (int i = 0; i < MAX_TRACKS; ++i) track_map[i] = -1;
    if (!extractor || AMediaExtractor_setDataSourceFd(extractor, input_fd, 0, input_info.st_size) != AMEDIA_OK) goto cleanup;
    muxer = AMediaMuxer_new(output_fd, AMEDIAMUXER_OUTPUT_FORMAT_MPEG_4);
    if (!muxer) goto cleanup;
    size_t tracks = AMediaExtractor_getTrackCount(extractor);
    if (tracks > MAX_TRACKS) tracks = MAX_TRACKS;
    for (size_t i = 0; i < tracks; ++i) {
        AMediaFormat *format = AMediaExtractor_getTrackFormat(extractor, i);
        const char *mime = NULL;
        if (!format) continue;
        if (AMediaFormat_getString(format, AMEDIAFORMAT_KEY_MIME, &mime) && mime &&
            (strncmp(mime, "video/", 6) == 0 || strncmp(mime, "audio/", 6) == 0)) {
            ssize_t mux_track = AMediaMuxer_addTrack(muxer, format);
            if (mux_track >= 0 && AMediaExtractor_selectTrack(extractor, i) == AMEDIA_OK) {
                track_map[i] = (int)mux_track;
                if (strncmp(mime, "video/", 6) == 0) video_tracks++;
            }
        }
        AMediaFormat_delete(format);
    }
    if (video_tracks == 0 || AMediaMuxer_start(muxer) != AMEDIA_OK) goto cleanup;
    started = 1;
    if (AMediaExtractor_seekTo(extractor, start_us, AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC) != AMEDIA_OK) goto cleanup;
    sample = malloc(VIDEO_SAMPLE_CAP);
    if (!sample) goto cleanup;
    int64_t base_pts = -1;
    for (;;) {
        ssize_t size = AMediaExtractor_readSampleData(extractor, sample, VIDEO_SAMPLE_CAP);
        if (size < 0) break;
        int source_track = AMediaExtractor_getSampleTrackIndex(extractor);
        int64_t pts = AMediaExtractor_getSampleTime(extractor);
        if (source_track < 0 || source_track >= MAX_TRACKS || track_map[source_track] < 0 || pts < 0) goto cleanup;
        if (pts > end_us) break;
        if (base_pts < 0) base_pts = pts;
        AMediaCodecBufferInfo info;
        info.offset = 0; info.size = (int32_t)size; info.presentationTimeUs = pts - base_pts;
        info.flags = AMediaExtractor_getSampleFlags(extractor);
        if (AMediaMuxer_writeSampleData(muxer, (size_t)track_map[source_track], sample, &info) != AMEDIA_OK) goto cleanup;
        written++;
        if (!AMediaExtractor_advance(extractor)) break;
    }
    okay = written > 0;

cleanup:
    free(sample);
    if (started && AMediaMuxer_stop(muxer) != AMEDIA_OK) okay = 0;
    if (muxer) AMediaMuxer_delete(muxer);
    if (extractor) AMediaExtractor_delete(extractor);
    close(input_fd);
    if (close(output_fd) != 0) okay = 0;
    if (!okay) { unlink(path); return fail(message, message_size, "Taglio video non riuscito: codec o intervallo non supportato."); }
    char published_uri[CT_MEDIA_PATH_SIZE];
    if (publish_file(path, "video/mp4", published_uri, sizeof(published_uri))) {
        unlink(path);
        if (message && message_size) snprintf(message, message_size,
            "MP4 salvato in Download/CronoTools. Il taglio si allinea al fotogramma chiave precedente. URI: %s", published_uri);
    } else if (message && message_size) {
        snprintf(message, message_size, "MP4 creato nell'archivio privato dell'app: %s. Non e' stato possibile copiarlo in Download.", path);
    }
    return 1;
}

int ct_media_save_qr(const char *text, unsigned char matrix[CT_QR_SIZE][CT_QR_SIZE],
                     char *message, size_t message_size) {
    if (!ct_qr_encode(text, matrix)) return fail(message, message_size, "QR non generato: usa 1-17 caratteri ASCII stampabili.");
    const int scale = 12, quiet = 4;
    const int width = (CT_QR_SIZE + quiet * 2) * scale;
    unsigned char *pixels = malloc((size_t)width * width * 4);
    if (!pixels) return fail(message, message_size, "Memoria insufficiente per generare il QR.");
    for (int y = 0; y < width; ++y) for (int x = 0; x < width; ++x) {
        int row = y / scale - quiet, col = x / scale - quiet;
        int black = row >= 0 && row < CT_QR_SIZE && col >= 0 && col < CT_QR_SIZE && matrix[row][col];
        unsigned char value = black ? 0 : 255;
        unsigned char *p = pixels + ((size_t)y * width + x) * 4;
        p[0] = p[1] = p[2] = value; p[3] = 255;
    }
    char path[CT_MEDIA_PATH_SIZE];
    int okay = output_path(path, sizeof(path), "qr", "png") && write_png(path, pixels, width, width);
    free(pixels);
    if (!okay) return fail(message, message_size, "Impossibile salvare il QR in PNG.");
    char published_uri[CT_MEDIA_PATH_SIZE];
    if (publish_file(path, "image/png", published_uri, sizeof(published_uri))) {
        unlink(path);
        if (message && message_size) snprintf(message, message_size, "QR PNG salvato in Download/CronoTools. URI: %s", published_uri);
    } else if (message && message_size) {
        snprintf(message, message_size, "QR PNG creato nell'archivio privato dell'app: %s. Non e' stato possibile copiarlo in Download.", path);
    }
    return 1;
}
