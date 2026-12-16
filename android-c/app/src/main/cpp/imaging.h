#ifndef CRONOTOOLS_IMAGING_H
#define CRONOTOOLS_IMAGING_H

/* Immagini RGBA 8 bit, alfa non premoltiplicato. */
typedef struct {
    int w, h;
    unsigned char *px;
} Image;

int img_alloc(Image *img, int w, int h);
void img_free(Image *img);
int img_copy(const Image *src, Image *dst);

/* Tutte le funzioni creano una nuova immagine in dst (che va liberata). */
int img_resize(const Image *src, int w, int h, Image *dst);
int img_crop(const Image *src, int x, int y, int w, int h, Image *dst);
/* Rotazione di un angolo qualsiasi (gradi, orario); la tela si allarga per contenere tutto. */
int img_rotate(const Image *src, float degrees, Image *dst);
int img_flip(const Image *src, int horizontal, int vertical, Image *dst);

typedef struct {
    float brightness;  /* percento, 100 = invariato */
    float contrast;
    float saturate;
    float sepia;       /* 0..100 */
    float blur;        /* px */
} FilterParams;

int img_filter(const Image *src, const FilterParams *params, Image *dst);
/* Ricolora mantenendo l'alfa (source-in). */
int img_colorize(const Image *src, const unsigned char rgb[3], Image *dst);
int img_has_transparency(const Image *img);
/* Rimpicciolisce (mai ingrandisce) perché il lato maggiore sia <= max_side. */
int img_fit(const Image *src, int max_side, Image *dst);

#endif
