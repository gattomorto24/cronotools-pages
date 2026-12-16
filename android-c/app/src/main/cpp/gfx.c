#include "gfx.h"

#include <android/log.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CronoGfx", __VA_ARGS__)

#define FLOATS_PER_VERTEX 15
#define MAX_VERTICES 96000
#define MAX_CLIP 16
#define MAX_OFFSET 16

enum { MODE_SHAPE = 0, MODE_TEXT = 1, MODE_IMAGE = 2, MODE_CAPSULE = 3, MODE_SHADOW = 4 };

static float vertices[MAX_VERTICES * FLOATS_PER_VERTEX];
static int vertex_count;

static GLuint program, aurora_program, vbo, quad_vbo;
static GLint a_pos, a_uv, a_local, a_color, a_param, a_mode, u_screen, u_tex, u_sat, au_sat;
static float saturation = 1.0f;
static GLint au_pos, au_res, au_dp, au_scroll, au_time, au_base, au_orb, au_orb_alpha, au_dot, au_dot_light;
static GLuint bound_texture;
static int screen_w, screen_h;
static float density = 1.0f;
static float opacity = 1.0f;

typedef struct { int x, y, w, h; } Clip;
static Clip clips[MAX_CLIP];
static int clip_depth;
static float offsets[MAX_OFFSET][2];
static int offset_depth;
static float off_x, off_y;

Color col_hex(uint32_t rgb, float alpha) {
    Color c = {((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, alpha};
    return c;
}

Color col_rgba(float r, float g, float b, float a) { Color c = {r, g, b, a}; return c; }

Color col_alpha(Color c, float alpha_mul) { c.a *= alpha_mul; return c; }

Color col_mix(Color a, Color b, float t) {
    Color c = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
    return c;
}

static const char *vertex_source =
    "attribute vec2 a_pos; attribute vec2 a_uv; attribute vec2 a_local; attribute vec4 a_color;\n"
    "attribute vec4 a_param; attribute float a_mode;\n"
    "uniform vec2 u_screen;\n"
    "varying vec2 v_uv; varying vec2 v_local; varying vec4 v_color; varying vec4 v_param; varying float v_mode;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_pos.x / u_screen.x * 2.0 - 1.0, 1.0 - a_pos.y / u_screen.y * 2.0, 0.0, 1.0);\n"
    "  v_uv = a_uv; v_local = a_local; v_color = a_color; v_param = a_param; v_mode = a_mode;\n"
    "}\n";

static const char *fragment_source =
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
    "varying vec2 v_uv; varying vec2 v_local; varying vec4 v_color; varying vec4 v_param; varying float v_mode;\n"
    "uniform sampler2D u_tex; uniform float u_sat;\n"
    "float sd_round(vec2 p, vec2 b, float r) {\n"
    "  vec2 q = abs(p) - b + vec2(r);\n"
    "  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;\n"
    "}\n"
    "void main() {\n"
    "  vec4 c = v_color;\n"
    "  if (v_mode < 0.5) {\n"
    "    float d = sd_round(v_local, v_param.xy, v_param.z);\n"
    "    float a = clamp(0.5 - d, 0.0, 1.0);\n"
    "    if (v_param.w > 0.0) a *= clamp(0.5 + d + v_param.w, 0.0, 1.0);\n"
    "    c.a *= a;\n"
    "  } else if (v_mode < 1.5) {\n"
    "    c.a *= texture2D(u_tex, v_uv).a;\n"
    "  } else if (v_mode < 2.5) {\n"
    "    vec4 t = texture2D(u_tex, v_uv);\n"
    "    float d = sd_round(v_local, v_param.xy, v_param.z);\n"
    "    c = vec4(t.rgb * c.rgb, t.a * c.a * clamp(0.5 - d, 0.0, 1.0));\n"
    "  } else if (v_mode < 3.5) {\n"
    "    vec2 ba = v_param.xy;\n"
    "    float h = clamp(dot(v_local, ba) / max(dot(ba, ba), 0.0001), 0.0, 1.0);\n"
    "    float d = length(v_local - ba * h) - v_param.z;\n"
    "    c.a *= clamp(0.5 - d, 0.0, 1.0);\n"
    "  } else {\n"
    "    float d = sd_round(v_local, v_param.xy, v_param.z);\n"
    "    c.a *= 1.0 - smoothstep(-v_param.w, v_param.w, d);\n"
    "  }\n"
    "  float l = dot(c.rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "  c.rgb = clamp(mix(vec3(l), c.rgb, u_sat), 0.0, 1.0);\n"
    "  gl_FragColor = c;\n"
    "}\n";

static const char *aurora_vertex_source =
    "attribute vec2 a_pos;\n"
    "void main() { gl_Position = vec4(a_pos, 0.0, 1.0); }\n";

static const char *aurora_fragment_source =
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
    "uniform vec2 u_res; uniform float u_dp; uniform float u_scroll; uniform float u_time;\n"
    "uniform vec3 u_base; uniform vec3 u_orb[4]; uniform float u_orb_alpha; uniform float u_dot; uniform float u_dot_light; uniform float u_sat;\n"
    "float ramp(float d) {\n"
    "  if (d < 0.45) return mix(1.0, 0.55, d / 0.45);\n"
    "  return mix(0.55, 0.0, clamp((d - 0.45) / 0.55, 0.0, 1.0));\n"
    "}\n"
    "vec3 orb(vec3 col, vec3 c, vec2 p, float w, vec2 center, vec2 radius) {\n"
    "  vec2 q = (p - center) / radius;\n"
    "  float a = ramp(length(q)) * u_orb_alpha;\n"
    "  return mix(col, c, a);\n"
    "}\n"
    "void main() {\n"
    "  float w = u_res.x / u_dp;\n"
    "  vec2 p = vec2(gl_FragCoord.x / u_dp, (u_res.y - gl_FragCoord.y) / u_dp + u_scroll);\n"
    "  float ty = mod(p.y, 1500.0);\n"
    "  vec2 t = vec2(p.x, ty);\n"
    "  float s = u_time * 0.12;\n"
    "  vec3 col = u_base;\n"
    "  col = orb(col, u_orb[2], t, w, vec2(w * (0.12 + 0.03 * sin(s * 0.9)), 1140.0 + 30.0 * cos(s * 0.7)), vec2(w * 0.95, 330.0));\n"
    "  col = orb(col, u_orb[3], t, w, vec2(w * (0.78 + 0.04 * cos(s * 0.8)), 900.0 + 40.0 * sin(s * 0.6)), vec2(w * 0.90, 420.0));\n"
    "  col = orb(col, u_orb[1], t, w, vec2(w * (1.00 - 0.04 * sin(s * 0.7)), 360.0 + 30.0 * sin(s)), vec2(w * 0.75, 300.0));\n"
    "  col = orb(col, u_orb[0], t, w, vec2(w * (0.04 + 0.04 * sin(s * 1.1)), 430.0 + 35.0 * cos(s * 0.9)), vec2(w * 0.85, 360.0));\n"
    "  vec2 g = mod(p, 24.0) - 12.0;\n"
    "  float dt = 1.0 - smoothstep(1.5, 2.0, length(g));\n"
    "  col = mix(col, vec3(u_dot_light), dt * u_dot);\n"
    "  float l = dot(col, vec3(0.2126, 0.7152, 0.0722));\n"
    "  col = clamp(mix(vec3(l), col, u_sat), 0.0, 1.0);\n"
    "  gl_FragColor = vec4(col, 1.0);\n"
    "}\n";

static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        LOGE("shader: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint link(const char *vs, const char *fs) {
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = GL_FALSE;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof(log), NULL, log);
        LOGE("link: %s", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

int gfx_init(void) {
    program = link(vertex_source, fragment_source);
    aurora_program = link(aurora_vertex_source, aurora_fragment_source);
    if (!program || !aurora_program) return 0;
    a_pos = glGetAttribLocation(program, "a_pos");
    a_uv = glGetAttribLocation(program, "a_uv");
    a_local = glGetAttribLocation(program, "a_local");
    a_color = glGetAttribLocation(program, "a_color");
    a_param = glGetAttribLocation(program, "a_param");
    a_mode = glGetAttribLocation(program, "a_mode");
    u_screen = glGetUniformLocation(program, "u_screen");
    u_tex = glGetUniformLocation(program, "u_tex");
    u_sat = glGetUniformLocation(program, "u_sat");
    au_sat = glGetUniformLocation(aurora_program, "u_sat");
    au_pos = glGetAttribLocation(aurora_program, "a_pos");
    au_res = glGetUniformLocation(aurora_program, "u_res");
    au_dp = glGetUniformLocation(aurora_program, "u_dp");
    au_scroll = glGetUniformLocation(aurora_program, "u_scroll");
    au_time = glGetUniformLocation(aurora_program, "u_time");
    au_base = glGetUniformLocation(aurora_program, "u_base");
    au_orb = glGetUniformLocation(aurora_program, "u_orb");
    au_orb_alpha = glGetUniformLocation(aurora_program, "u_orb_alpha");
    au_dot = glGetUniformLocation(aurora_program, "u_dot");
    au_dot_light = glGetUniformLocation(aurora_program, "u_dot_light");
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &quad_vbo);
    static const float quad[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glBindBuffer(GL_ARRAY_BUFFER, quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    return 1;
}

void gfx_release(void) {
    program = aurora_program = vbo = quad_vbo = 0;
    bound_texture = 0;
}

float gfx_dp(void) { return density; }
float gfx_width(void) { return screen_w / density; }
float gfx_height(void) { return screen_h / density; }

static void flush(void) {
    if (vertex_count == 0) return;
    glUseProgram(program);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertex_count * FLOATS_PER_VERTEX * sizeof(float)), vertices, GL_STREAM_DRAW);
    const GLsizei stride = FLOATS_PER_VERTEX * sizeof(float);
    glEnableVertexAttribArray((GLuint)a_pos);
    glEnableVertexAttribArray((GLuint)a_uv);
    glEnableVertexAttribArray((GLuint)a_local);
    glEnableVertexAttribArray((GLuint)a_color);
    glEnableVertexAttribArray((GLuint)a_param);
    glEnableVertexAttribArray((GLuint)a_mode);
    glVertexAttribPointer((GLuint)a_pos, 2, GL_FLOAT, GL_FALSE, stride, (void *)0);
    glVertexAttribPointer((GLuint)a_uv, 2, GL_FLOAT, GL_FALSE, stride, (void *)(2 * sizeof(float)));
    glVertexAttribPointer((GLuint)a_local, 2, GL_FLOAT, GL_FALSE, stride, (void *)(4 * sizeof(float)));
    glVertexAttribPointer((GLuint)a_color, 4, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));
    glVertexAttribPointer((GLuint)a_param, 4, GL_FLOAT, GL_FALSE, stride, (void *)(10 * sizeof(float)));
    glVertexAttribPointer((GLuint)a_mode, 1, GL_FLOAT, GL_FALSE, stride, (void *)(14 * sizeof(float)));
    glUniform2f(u_screen, (float)screen_w, (float)screen_h);
    glUniform1i(u_tex, 0);
    glUniform1f(u_sat, saturation);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, bound_texture);
    glDrawArrays(GL_TRIANGLES, 0, vertex_count);
    vertex_count = 0;
}

static void apply_clip(void) {
    if (clip_depth == 0) {
        glDisable(GL_SCISSOR_TEST);
        return;
    }
    Clip c = clips[clip_depth - 1];
    glEnable(GL_SCISSOR_TEST);
    glScissor(c.x, screen_h - (c.y + c.h), c.w > 0 ? c.w : 0, c.h > 0 ? c.h : 0);
}

void gfx_begin(int width_px, int height_px, float dp) {
    screen_w = width_px;
    screen_h = height_px;
    density = dp > 0 ? dp : 1.0f;
    vertex_count = 0;
    clip_depth = 0;
    offset_depth = 0;
    off_x = off_y = 0;
    opacity = 1.0f;
    bound_texture = 0;
    glViewport(0, 0, width_px, height_px);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

void gfx_end(void) {
    flush();
    glDisable(GL_SCISSOR_TEST);
}

void gfx_aurora(const AuroraTheme *t, float scroll_dp, float time, int animate) {
    flush();
    glUseProgram(aurora_program);
    glBindBuffer(GL_ARRAY_BUFFER, quad_vbo);
    glEnableVertexAttribArray((GLuint)au_pos);
    glVertexAttribPointer((GLuint)au_pos, 2, GL_FLOAT, GL_FALSE, 0, (void *)0);
    glUniform2f(au_res, (float)screen_w, (float)screen_h);
    glUniform1f(au_dp, density);
    glUniform1f(au_scroll, scroll_dp);
    glUniform1f(au_time, animate ? fmodf(time, 3600.0f) : 0.0f);
    glUniform3f(au_base, t->base[0], t->base[1], t->base[2]);
    glUniform3fv(au_orb, 4, &t->orb[0][0]);
    glUniform1f(au_orb_alpha, t->orb_alpha);
    glUniform1f(au_dot, t->dot_alpha);
    glUniform1f(au_dot_light, t->dot_light);
    glUniform1f(au_sat, saturation);
    glDisable(GL_BLEND);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glEnable(GL_BLEND);
    glDisableVertexAttribArray((GLuint)au_pos);
}

static void use_texture(GLuint texture) {
    if (texture != bound_texture) {
        flush();
        bound_texture = texture;
    }
}

static void put_vertex(float *v, float x, float y, float u, float vv, float lx, float ly, Color c,
                       const float p[4], float mode) {
    v[0] = x; v[1] = y; v[2] = u; v[3] = vv; v[4] = lx; v[5] = ly;
    v[6] = c.r; v[7] = c.g; v[8] = c.b; v[9] = c.a * opacity;
    v[10] = p[0]; v[11] = p[1]; v[12] = p[2]; v[13] = p[3]; v[14] = mode;
}

/* Quad in px; locali e uv per i quattro angoli; colori tl, tr, bl, br. */
static void emit(float x0, float y0, float x1, float y1, float lx0, float ly0, float lx1, float ly1,
                 float u0, float v0, float u1, float v1, Color tl, Color tr, Color bl, Color br,
                 const float p[4], float mode) {
    if (vertex_count + 6 > MAX_VERTICES) flush();
    float *v = &vertices[vertex_count * FLOATS_PER_VERTEX];
    put_vertex(v + 0 * FLOATS_PER_VERTEX, x0, y0, u0, v0, lx0, ly0, tl, p, mode);
    put_vertex(v + 1 * FLOATS_PER_VERTEX, x1, y0, u1, v0, lx1, ly0, tr, p, mode);
    put_vertex(v + 2 * FLOATS_PER_VERTEX, x1, y1, u1, v1, lx1, ly1, br, p, mode);
    put_vertex(v + 3 * FLOATS_PER_VERTEX, x0, y0, u0, v0, lx0, ly0, tl, p, mode);
    put_vertex(v + 4 * FLOATS_PER_VERTEX, x1, y1, u1, v1, lx1, ly1, br, p, mode);
    put_vertex(v + 5 * FLOATS_PER_VERTEX, x0, y1, u0, v1, lx0, ly1, bl, p, mode);
    vertex_count += 6;
}

static int offscreen(float x0, float y0, float x1, float y1) {
    if (x1 < 0 || y1 < 0 || x0 > screen_w || y0 > screen_h) return 1;
    if (clip_depth) {
        Clip c = clips[clip_depth - 1];
        if (x1 < c.x || y1 < c.y || x0 > c.x + c.w || y0 > c.y + c.h) return 1;
    }
    return 0;
}

static void shape(float x, float y, float w, float h, float r, float border, float blur,
                  Color tl, Color tr, Color bl, Color br, float mode) {
    if (w <= 0 || h <= 0) return;
    const float d = density;
    float px = (x + off_x) * d, py = (y + off_y) * d, pw = w * d, ph = h * d;
    float rad = r * d;
    if (rad > pw * 0.5f) rad = pw * 0.5f;
    if (rad > ph * 0.5f) rad = ph * 0.5f;
    float pad = mode == MODE_SHADOW ? blur * d * 2.0f + 1.0f : 1.5f;
    float x0 = px - pad, y0 = py - pad, x1 = px + pw + pad, y1 = py + ph + pad;
    if (offscreen(x0, y0, x1, y1)) return;
    float cx = px + pw * 0.5f, cy = py + ph * 0.5f;
    float p[4] = {pw * 0.5f, ph * 0.5f, rad, mode == MODE_SHADOW ? blur * d : border * d};
    if (mode == MODE_SHADOW) {
        /* il blur allarga la forma: l'SDF centra il bordo sfumato sul contorno */
        if (p[2] < 0) p[2] = 0;
    }
    emit(x0, y0, x1, y1, x0 - cx, y0 - cy, x1 - cx, y1 - cy, 0, 0, 0, 0, tl, tr, bl, br, p, mode);
}

void gfx_rect(float x, float y, float w, float h, Color c) { shape(x, y, w, h, 0, 0, 0, c, c, c, c, MODE_SHAPE); }
void gfx_rrect(float x, float y, float w, float h, float r, Color c) { shape(x, y, w, h, r, 0, 0, c, c, c, c, MODE_SHAPE); }
void gfx_rrect_vgrad(float x, float y, float w, float h, float r, Color top, Color bottom) {
    shape(x, y, w, h, r, 0, 0, top, top, bottom, bottom, MODE_SHAPE);
}
void gfx_rrect_grad4(float x, float y, float w, float h, float r, Color tl, Color tr, Color bl, Color br) {
    shape(x, y, w, h, r, 0, 0, tl, tr, bl, br, MODE_SHAPE);
}
void gfx_rrect_border(float x, float y, float w, float h, float r, float width, Color c) {
    shape(x, y, w, h, r, width, 0, c, c, c, c, MODE_SHAPE);
}
void gfx_rrect_border_vgrad(float x, float y, float w, float h, float r, float width, Color top, Color bottom) {
    shape(x, y, w, h, r, width, 0, top, top, bottom, bottom, MODE_SHAPE);
}
void gfx_shadow(float x, float y, float w, float h, float r, float blur, Color c) {
    shape(x, y, w, h, r, 0, blur, c, c, c, c, MODE_SHADOW);
}
void gfx_circle(float cx, float cy, float radius, Color c) {
    shape(cx - radius, cy - radius, radius * 2, radius * 2, radius, 0, 0, c, c, c, c, MODE_SHAPE);
}
void gfx_ring(float cx, float cy, float radius, float width, Color c) {
    shape(cx - radius, cy - radius, radius * 2, radius * 2, radius, width, 0, c, c, c, c, MODE_SHAPE);
}

void gfx_line(float x0, float y0, float x1, float y1, float width, Color c) {
    const float d = density;
    float ax = (x0 + off_x) * d, ay = (y0 + off_y) * d, bx = (x1 + off_x) * d, by = (y1 + off_y) * d;
    float hw = width * d * 0.5f;
    float pad = hw + 1.5f;
    float qx0 = fminf(ax, bx) - pad, qy0 = fminf(ay, by) - pad, qx1 = fmaxf(ax, bx) + pad, qy1 = fmaxf(ay, by) + pad;
    if (offscreen(qx0, qy0, qx1, qy1)) return;
    float p[4] = {bx - ax, by - ay, hw, 0};
    emit(qx0, qy0, qx1, qy1, qx0 - ax, qy0 - ay, qx1 - ax, qy1 - ay, 0, 0, 0, 0, c, c, c, c, p, MODE_CAPSULE);
}

void gfx_image(GLuint texture, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
               float radius, Color tint) {
    if (!texture || w <= 0 || h <= 0) return;
    const float d = density;
    float px = (x + off_x) * d, py = (y + off_y) * d, pw = w * d, ph = h * d;
    if (offscreen(px, py, px + pw, py + ph)) return;
    use_texture(texture);
    float rad = radius * d;
    if (rad > pw * 0.5f) rad = pw * 0.5f;
    if (rad > ph * 0.5f) rad = ph * 0.5f;
    float p[4] = {pw * 0.5f, ph * 0.5f, rad, 0};
    emit(px, py, px + pw, py + ph, -pw * 0.5f, -ph * 0.5f, pw * 0.5f, ph * 0.5f, u0, v0, u1, v1,
         tint, tint, tint, tint, p, MODE_IMAGE);
}

void gfx_glyph_px(GLuint atlas, float x0, float y0, float x1, float y1,
                  float u0, float v0, float u1, float v1, Color left, Color right) {
    x0 += off_x * density; x1 += off_x * density;
    y0 += off_y * density; y1 += off_y * density;
    if (offscreen(x0, y0, x1, y1)) return;
    use_texture(atlas);
    static const float p[4] = {0, 0, 0, 0};
    emit(x0, y0, x1, y1, 0, 0, 0, 0, u0, v0, u1, v1, left, right, left, right, p, MODE_TEXT);
}

void gfx_push_clip(float x, float y, float w, float h) {
    if (clip_depth >= MAX_CLIP) return;
    flush();
    const float d = density;
    int cx = (int)floorf((x + off_x) * d), cy = (int)floorf((y + off_y) * d);
    int cx1 = (int)ceilf((x + off_x + w) * d), cy1 = (int)ceilf((y + off_y + h) * d);
    if (clip_depth) {
        Clip p = clips[clip_depth - 1];
        if (cx < p.x) cx = p.x;
        if (cy < p.y) cy = p.y;
        if (cx1 > p.x + p.w) cx1 = p.x + p.w;
        if (cy1 > p.y + p.h) cy1 = p.y + p.h;
    }
    Clip c = {cx, cy, cx1 - cx, cy1 - cy};
    if (c.w < 0) c.w = 0;
    if (c.h < 0) c.h = 0;
    clips[clip_depth++] = c;
    apply_clip();
}

void gfx_pop_clip(void) {
    if (clip_depth == 0) return;
    flush();
    clip_depth--;
    apply_clip();
}

void gfx_push_offset(float dx, float dy) {
    if (offset_depth >= MAX_OFFSET) return;
    offsets[offset_depth][0] = off_x;
    offsets[offset_depth][1] = off_y;
    offset_depth++;
    off_x += dx;
    off_y += dy;
}

void gfx_pop_offset(void) {
    if (offset_depth == 0) return;
    offset_depth--;
    off_x = offsets[offset_depth][0];
    off_y = offsets[offset_depth][1];
}

void gfx_set_saturation(float value) {
    if (value != saturation) flush();
    saturation = value;
}

void gfx_set_opacity(float value) { opacity = value < 0 ? 0 : (value > 1 ? 1 : value); }
float gfx_opacity(void) { return opacity; }

GLuint gfx_texture_rgba(const unsigned char *rgba, int width, int height, int smooth) {
    flush();
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindTexture(GL_TEXTURE_2D, bound_texture);
    return texture;
}

void gfx_texture_update(GLuint texture, const unsigned char *rgba, int width, int height) {
    if (!texture) return;
    flush();
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindTexture(GL_TEXTURE_2D, bound_texture);
}

void gfx_texture_free(GLuint *texture) {
    if (!texture || !*texture) return;
    flush();
    if (bound_texture == *texture) bound_texture = 0;
    glDeleteTextures(1, texture);
    *texture = 0;
}
