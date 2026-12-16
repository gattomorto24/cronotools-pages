#ifndef CRONOTOOLS_QR_H
#define CRONOTOOLS_QR_H

#include <stddef.h>

#define CT_QR_MAX 177

enum { CT_QR_ECC_L = 0, CT_QR_ECC_M = 1, CT_QR_ECC_Q = 2, CT_QR_ECC_H = 3 };

typedef struct {
    int size;      /* moduli per lato (21..177) */
    int version;   /* 1..40 */
    unsigned char dark[CT_QR_MAX * CT_QR_MAX];
} CtQr;

/* Codifica il testo (byte UTF-8) nella versione più piccola che lo contiene.
   Restituisce 0 se il testo è vuoto o troppo lungo. */
int ct_qr_encode(const char *text, int ecc, CtQr *qr);
int ct_qr_get(const CtQr *qr, int x, int y);
/* 1 se il modulo fa parte di uno dei tre quadrati d'angolo (7x7). */
int ct_qr_in_finder(const CtQr *qr, int x, int y);

/* Stili come qr-code-styling sul sito. */
enum { QR_DOTS_SQUARE, QR_DOTS_DOTS, QR_DOTS_ROUNDED, QR_DOTS_EXTRA_ROUNDED, QR_DOTS_CLASSY, QR_DOTS_CLASSY_ROUNDED };
enum { QR_CORNER_SQUARE, QR_CORNER_DOT, QR_CORNER_EXTRA_ROUNDED };

typedef struct {
    int dots;
    int corners;
    unsigned char fg[3];
    unsigned char bg[3];
    const unsigned char *logo;  /* RGBA facoltativo */
    int logo_w, logo_h;
} CtQrStyle;

/* Disegna il QR in un'immagine RGBA quadrata di lato size_px (margine come sul sito: 32/1000). */
int ct_qr_render(const CtQr *qr, const CtQrStyle *style, int size_px, unsigned char *rgba);

#endif
