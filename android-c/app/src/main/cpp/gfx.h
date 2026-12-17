#ifndef CRONOTOOLS_GFX_H
#define CRONOTOOLS_GFX_H

#include <GLES2/gl2.h>
#include <stdint.h>

/* Renderer 2D in OpenGL ES 2: rettangoli arrotondati con SDF, testo, immagini,
 * tratti per le icone e lo sfondo aurora del sito. Tutte le coordinate sono in dp. */

typedef struct { float r, g, b, a; } Color;

Color col_hex(uint32_t rgb, float alpha);
Color col_rgba(float r, float g, float b, float a);
Color col_alpha(Color c, float alpha_mul);
Color col_mix(Color a, Color b, float t);

int gfx_init(void);
void gfx_release(void);
void gfx_begin(int width_px, int height_px, float dp);
void gfx_end(void);
float gfx_dp(void);
float gfx_width(void);   /* in dp */
float gfx_height(void);  /* in dp */

typedef struct {
    float base[3];
    float orb[4][3];
    float orb_alpha;
    float dot_alpha;
    float dot_light;     /* 1 = punti chiari, 0 = scuri */
} AuroraTheme;
void gfx_aurora(const AuroraTheme *theme, float scroll_dp, float time, int animate);

void gfx_rect(float x, float y, float w, float h, Color c);
void gfx_rrect(float x, float y, float w, float h, float r, Color c);
void gfx_rrect_vgrad(float x, float y, float w, float h, float r, Color top, Color bottom);
void gfx_rrect_grad4(float x, float y, float w, float h, float r, Color tl, Color tr, Color bl, Color br);
void gfx_rrect_border(float x, float y, float w, float h, float r, float width, Color c);
void gfx_rrect_border_vgrad(float x, float y, float w, float h, float r, float width, Color top, Color bottom);
void gfx_shadow(float x, float y, float w, float h, float r, float blur, Color c);
void gfx_circle(float cx, float cy, float radius, Color c);
void gfx_ring(float cx, float cy, float radius, float width, Color c);
void gfx_line(float x0, float y0, float x1, float y1, float width, Color c);
void gfx_image(GLuint texture, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
               float radius, Color tint);
/* Quad di testo: coordinate in px già agganciate alla griglia. */
void gfx_glyph_px(GLuint atlas, float x0, float y0, float x1, float y1,
                  float u0, float v0, float u1, float v1, Color left, Color right);

void gfx_push_clip(float x, float y, float w, float h);
void gfx_pop_clip(void);
void gfx_push_offset(float dx, float dy);
void gfx_pop_offset(void);
void gfx_set_opacity(float opacity);
/* 0 = scala di grigi, 1 = normale, >1 = colori saturi (vale per tutto il frame). */
void gfx_set_saturation(float saturation);
float gfx_opacity(void);

GLuint gfx_texture_rgba(const unsigned char *rgba, int width, int height, int smooth);
void gfx_texture_update(GLuint texture, const unsigned char *rgba, int width, int height);
void gfx_texture_free(GLuint *texture);

#endif
