#ifndef CRONOTOOLS_PLATFORM_H
#define CRONOTOOLS_PLATFORM_H

#include <android/native_activity.h>
#include <jni.h>
#include <stddef.h>

/* Servizi Android raggiunti via JNI dal thread nativo (che resta agganciato alla JVM). */

void platform_init(ANativeActivity *activity);
void platform_release(void);
JNIEnv *platform_env(void);
jobject platform_activity(void);
const char *platform_data_dir(void);
int platform_jni_check(void); /* 1 se c'era un'eccezione Java (viene ripulita) */
JavaVM *platform_vm(void);
/* versionName del pacchetto installato (es. "3.6.1"). */
void platform_app_version(char *out, size_t size);

int platform_key_unicode(int device_id, int key_code, int meta_state);
void platform_show_keyboard(int show);
/* Tastiera con un campo di testo Android invisibile, così arrivano anche accenti e simboli.
   kind: 0 testo su una riga, 1 più righe, 2 numeri. open restituisce 0 se si ripiega sui
   soli tasti. poll riporta in buf il testo scritto dall'ultima chiamata (1 se è cambiato);
   set aggiorna il campo quando l'app cambia il testo da sola. */
int platform_keyboard_open(const char *text, int kind);
void platform_keyboard_close(void);
void platform_keyboard_set(const char *text);
int platform_keyboard_poll(char *buf, int cap);
/* Margini di sistema in dp: alto, destra, basso, sinistra; ime = altezza tastiera. */
int platform_insets(float dp, float out[4], float *ime);
int platform_clipboard_set(const char *text);
char *platform_clipboard_get(void);
int platform_open_url(const char *url);
/* Apre l'installazione di Android per un APK (content://), concedendo la lettura all'installer. */
int platform_install_apk(const char *uri);
int platform_share_text(const char *text);

/* Salva in Download/CronoTools tramite MediaStore. */
int platform_save_download(const char *name, const char *mime, const void *data, size_t size,
                           char *message, size_t message_size);

typedef struct {
    char uri[256];
    char name[160];
    unsigned long long bytes;
    long long duration_ms;
    int width;
    int height;
} MediaItem;

/* 1 = accesso concesso, 0 = richiesta inviata/da concedere. */
int platform_media_permission(int video, int request);
int platform_media_query(int video, MediaItem *items, int capacity);
int platform_open_fd(const char *uri);
int platform_thumbnail(const char *uri, int size, unsigned char **rgba, int *width, int *height);
int platform_video_frame(const char *uri, long long time_us, int max_size,
                         unsigned char **rgba, int *width, int *height);

enum { CT_FORMAT_PNG = 0, CT_FORMAT_JPG = 1, CT_FORMAT_WEBP = 2 };
int platform_encode_image(const unsigned char *rgba, int width, int height, int format, int quality,
                          unsigned char **out, size_t *out_size);
int platform_encode_pdf(const unsigned char *rgba, int width, int height, unsigned char **out, size_t *out_size);

#endif
