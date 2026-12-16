#ifndef CRONOTOOLS_MEDIA_TOOLS_H
#define CRONOTOOLS_MEDIA_TOOLS_H

#include <stddef.h>
#include <android/native_activity.h>
#include "qr.h"

#define CT_MEDIA_LIMIT 48
#define CT_MEDIA_PATH_SIZE 1024

typedef struct {
    char path[CT_MEDIA_PATH_SIZE];
    char name[160];
    unsigned long long bytes;
} CtMediaFile;

void ct_media_init(ANativeActivity *activity);
int ct_media_scan(int video, CtMediaFile *files, int capacity, char *message, size_t message_size);
int ct_media_process_image(int operation, const CtMediaFile *file, char *message, size_t message_size);
int ct_media_trim_video(const CtMediaFile *file, const char *range, char *message, size_t message_size);
int ct_media_save_qr(const char *text, unsigned char matrix[CT_QR_SIZE][CT_QR_SIZE],
                     char *message, size_t message_size);

#endif
