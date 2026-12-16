#ifndef CRONOTOOLS_MEDIA_H
#define CRONOTOOLS_MEDIA_H

#include <stddef.h>
#include "imaging.h"

/* Decodifica (rispettando l'orientamento EXIF) riducendo il lato maggiore a max_side. */
int media_decode_image(const char *uri, int max_side, Image *out, int *orig_w, int *orig_h,
                       char *message, size_t message_size);

enum { SAVE_PNG = 0, SAVE_JPG = 1, SAVE_WEBP = 2, SAVE_PDF = 3 };
const char *media_extension(int format);
/* Codifica e salva in Download/CronoTools; restituisce la dimensione del file. */
long media_save_image(const Image *img, int format, const char *base_name, char *message, size_t message_size);
/* Data URL Base64 (PNG, o JPEG se jpeg != 0). Da liberare con free. */
char *media_data_url(const Image *img, int jpeg);

/* Taglia senza ricodificare, dal fotogramma chiave precedente a start. */
int media_trim_video(const char *uri, const char *base_name, double start_s, double end_s,
                     char *message, size_t message_size);

/* Nome del file senza estensione. */
void media_base_name(const char *name, char *out, size_t out_size);
void media_format_size(unsigned long long bytes, char *out, size_t out_size);

#endif
