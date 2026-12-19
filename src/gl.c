/* gl.c - presentazione OpenGL 3.3: scala, filtri e livello del menu.
 * Ripreso da Pray for Death: Dead Again (stessa famiglia di progetti), adattato a Fightin' Spirit CD32:
 * l'immagine e' 640x288 (pixel hires, righe PAL) mostrata in proporzione 4:3 sui 320x256 visibili.
 *
 *
 * The filters are a GLSL port of the Direct3D shader of SSF2T DOS Edition
 * Remastered (same project family): Sharp, Smooth (sharp-bilinear), Scanline
 * and CRT with curvature, phosphor mask, glow and vignette. The source picture
 * is an RGBA texture: the game frame (320 or wider) or its 2xBR-smoothed
 * version; the scanlines always follow the game's 200 lines. */
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define HD_SCALE 4
#include <SDL.h>
#ifndef APIENTRY
#ifdef _WIN32
#define APIENTRY __stdcall
#else
#define APIENTRY
#endif
#endif

typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef float GLfloat; typedef char GLchar;
typedef unsigned char GLboolean; typedef void GLvoid;
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_BGRA 0x80E1
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_TRIANGLES 0x0004
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TEXTURE0 0x84C0
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_PACK_ALIGNMENT 0x0D05

#define GLFUNCS \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glClear, (GLbitfield)) \
    X(void, glGenTextures, (GLsizei, GLuint *)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
    X(void, glPixelStorei, (GLenum, GLint)) \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, glActiveTexture, (GLenum)) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint)) \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, glUseProgram, (GLuint)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *)) \
    X(void, glUniform1f, (GLint, GLfloat)) \
    X(void, glUniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, glUniform1i, (GLint, GLint)) \
    X(void, glGenVertexArrays, (GLsizei, GLuint *)) \
    X(void, glBindVertexArray, (GLuint))
#define X(r, n, a) static r (APIENTRY *p_##n) a;
GLFUNCS
#undef X

static const char *vs_src =
"#version 330 core\n"
"void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n";

static const char *fs_src =
"#version 330 core\n"
"uniform sampler2D tSrc; uniform sampler2D tOvl; uniform sampler2D tHd; uniform sampler2D tSide;\n"
"uniform vec2 outSize, viewPos, viewSize, srcSize, logSize;\n"
"uniform float filt, scan, curve, mask, vign, bloom, ovlOn, hdOn, sideOn, sideOver;\n"
"out vec4 frag;\n"
"vec3 px(ivec2 p) { p = clamp(p, ivec2(0), ivec2(srcSize) - 1); return texelFetch(tSrc, p, 0).rgb; }\n"
/* sharp = point; smooth = 'sharp bilinear': a soft edge about one output pixel wide */
"vec3 sampleSrc(vec2 uv, float soft) {\n"
"  if (soft < 0.5) return px(ivec2(floor(uv * srcSize)));\n"
"  vec2 sp = uv * srcSize - 0.5; vec2 f = fract(sp); ivec2 i = ivec2(floor(sp));\n"
"  vec2 scale = viewSize / srcSize; f = clamp((f - 0.5) * scale + 0.5, 0.0, 1.0);\n"
"  vec3 a = mix(px(i), px(i + ivec2(1,0)), f.x), b = mix(px(i + ivec2(0,1)), px(i + ivec2(1,1)), f.x);\n"
"  return mix(a, b, f.y); }\n"
/* pixel art: il gioco e' lowres, la texture ha due texel per pixel: si lavora sulla griglia lowres */
"vec3 lp(ivec2 p) { return px(ivec2(p.x * 2, p.y)); }\n"
"float df(vec3 a, vec3 b) { vec3 d = a - b; float y = dot(d, vec3(0.299, 0.587, 0.114));\n"
"  return 48.0 * abs(y) + 7.0 * abs(dot(d, vec3(-0.169, -0.331, 0.5))) + 6.0 * abs(dot(d, vec3(0.5, -0.419, -0.081))); }\n"
/* xBR (livelli 1 e 2) scritto per questo programma: bordi diagonali e quasi orizzontali/verticali */
"vec3 xbr(vec2 uv) {\n"
"  vec2 ls = vec2(srcSize.x * 0.5, srcSize.y); vec2 sp = uv * ls; ivec2 e = ivec2(floor(sp)); vec2 fp = fract(sp);\n"
"  ivec2 d = ivec2(fp.x >= 0.5 ? 1 : -1, fp.y >= 0.5 ? 1 : -1); vec2 g = (fp - 0.5) * vec2(d) + 0.5;\n"
"  vec3 E = lp(e), F = lp(e + ivec2(d.x, 0)), H = lp(e + ivec2(0, d.y)), I = lp(e + d), B = lp(e - ivec2(0, d.y)), D = lp(e - ivec2(d.x, 0));\n"
"  vec3 C = lp(e + ivec2(d.x, -d.y)), G = lp(e + ivec2(-d.x, d.y)), F4 = lp(e + ivec2(2 * d.x, 0)), H5 = lp(e + ivec2(0, 2 * d.y));\n"
"  vec3 I4 = lp(e + ivec2(2 * d.x, d.y)), I5 = lp(e + ivec2(d.x, 2 * d.y));\n"
"  float we = df(E, C) + df(E, G) + df(I, F4) + df(I, H5) + 4.0 * df(H, F);\n"
"  float wi = df(H, D) + df(H, I5) + df(F, I4) + df(F, B) + 4.0 * df(E, I);\n"
"  if (!(we < wi) || df(E, F) < 1.0 && df(E, H) < 1.0) return E;\n"
"  vec3 P = df(E, F) <= df(E, H) ? F : H;\n"
"  float aa = 0.08 * (ls.y / viewSize.y) * 8.0 + 0.02;\n"
"  float a = smoothstep(1.5 - aa, 1.5 + aa, g.x + g.y);\n"
"  float fg = df(F, G), hc = df(H, C);\n"
"  if (2.0 * fg <= hc && E != G && D != G) a = max(a, smoothstep(1.25 - aa, 1.25 + aa, 0.5 * g.x + g.y));\n"
"  if (2.0 * hc <= fg && E != C && B != C) a = max(a, smoothstep(1.25 - aa, 1.25 + aa, g.x + 0.5 * g.y));\n"
"  return mix(E, P, a); }\n"
/* composito PAL: luminanza poco sfocata, colore molto sfocato in orizzontale */
"vec3 composite(vec2 uv) {\n"
"  vec2 ls = vec2(srcSize.x * 0.5, srcSize.y); vec2 sp = uv * ls; ivec2 e = ivec2(floor(sp)); float fx = fract(sp.x) - 0.5;\n"
"  mat3 toY = mat3(0.299, -0.147, 0.615, 0.587, -0.289, -0.515, 0.114, 0.436, -0.100);\n"
"  mat3 toR = mat3(1.0, 1.0, 1.0, 0.0, -0.395, 2.032, 1.140, -0.581, 0.0);\n"
"  float y = 0.0, wy = 0.0; vec2 c = vec2(0.0); float wc = 0.0;\n"
"  for (int k = -3; k <= 3; k++) { vec3 q = toY * lp(e + ivec2(k, 0)); float dx = float(k) - fx;\n"
"    float a = exp(-dx * dx * 1.6), b = exp(-dx * dx * 0.22); y += q.x * a; wy += a; c += q.yz * b; wc += b; }\n"
"  return clamp(toR * vec3(y / wy, c / wc), 0.0, 1.0); }\n"
"vec2 warp(vec2 uv, float k) { vec2 c = uv * 2.0 - 1.0; c *= 1.0 + k * vec2(c.y * c.y * 0.25, c.x * c.x * 0.35); return c * 0.5 + 0.5; }\n"
"void main() {\n"
"  vec2 pos = vec2(gl_FragCoord.x, outSize.y - gl_FragCoord.y);\n"
"  vec2 uv0 = (pos - viewPos) / viewSize; vec2 uv = uv0;\n"
"  vec3 col = vec3(0.0);\n"
/* 0 nitido, 1 morbido, 2 scanline, 3 CRT, 4 xBR, 5 xBR + scanline, 6 LCD, 7 composito PAL, 8 CRT Trinitron */
"  int fm = int(filt + 0.5);\n"
"  bool crt = fm == 3 || fm == 8;\n"
"  if (crt || fm == 7) uv = warp(uv0, fm == 7 ? curve * 0.5 : curve);\n"
"  if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))) {\n"
"    if (fm == 4 || fm == 5) col = xbr(uv); else if (fm == 7) col = composite(uv);\n"
"    else col = sampleSrc(uv, fm == 0 || fm == 2 || fm == 6 ? 0.0 : 1.0);\n"
"    if (fm == 6) { vec2 f = fract(uv * vec2(srcSize.x * 0.5, srcSize.y)); float t = 0.18;\n"
"      float g = smoothstep(0.0, t, f.x) * smoothstep(0.0, t, 1.0 - f.x) * smoothstep(0.0, t, f.y) * smoothstep(0.0, t, 1.0 - f.y);\n"
"      col *= mix(0.62, 1.04, g); col = mix(col, vec3(0.06, 0.07, 0.06), 0.06); }\n"
/* HD sprites, premultiplied, over the picture */
"    if (hdOn > 0.5) { vec4 h = texture(tHd, uv); col = col * (1.0 - h.a) + h.rgb; }\n"
"    if (fm == 2 || crt || fm == 5 || fm == 7) {\n"
"      float y = fract(uv.y * logSize.y);\n"
"      float beam = crt ? exp(-pow((y - 0.5) * 2.2, 2.0) * 2.5) : (y < 0.5 ? 1.0 : 0.0);\n"
"      float lum = dot(col, vec3(0.3, 0.59, 0.11));\n"
"      if (fm == 7) beam = exp(-pow((y - 0.5) * 2.0, 2.0) * 1.6);\n"
"      float w = mix(1.0, beam, scan * (fm == 7 ? 0.5 : 1.0) * (crt || fm == 7 ? (1.0 - 0.35 * lum) : 1.0));\n"
"      col *= crt ? w * (1.0 + 0.30 * scan) : fm == 7 ? w * (1.0 + 0.12 * scan) : w;\n"
"    }\n"
"    if (crt) {\n"
"      if (mask > 0.0) { int m = fm == 8 ? int(pos.x) % 3 : (int(pos.x) + 3 * ((int(pos.y) / 2) & 1)) % 3; vec3 mk = m == 0 ? vec3(1.0, 0.7, 0.7) : m == 1 ? vec3(0.7, 1.0, 0.7) : vec3(0.7, 0.7, 1.0);\n"
"        col *= mix(vec3(1.0), mk * 1.18, mask); }\n"
"      if (bloom > 0.0) { vec2 d = 1.0 / logSize;\n"
"        vec3 g = sampleSrc(uv + vec2(d.x, 0.0), 1.0) + sampleSrc(uv - vec2(d.x, 0.0), 1.0) + sampleSrc(uv + vec2(0.0, d.y), 1.0) + sampleSrc(uv - vec2(0.0, d.y), 1.0);\n"
"        col += g * 0.25 * bloom * 0.18; }\n"
"      vec2 v = uv * (1.0 - uv); float vg = pow(clamp(v.x * v.y * 18.0, 0.0, 1.0), vign);\n"
"      vec2 e = smoothstep(0.0, 0.004 * (1.0 + curve * 4.0), uv) * smoothstep(0.0, 0.004 * (1.0 + curve * 4.0), 1.0 - uv);\n"
"      col *= vg * e.x * e.y;\n"
"    }\n"
"  }\n"
/* artwork and move panels: at the sides, or over everything when the artwork is a bezel */
"  if (sideOn > 0.5) { vec4 s = texelFetch(tSide, ivec2(pos), 0);\n"
"    bool outside = any(lessThan(uv0, vec2(0.0))) || any(greaterThan(uv0, vec2(1.0)));\n"
"    if (outside || sideOver > 0.5) col = mix(col, s.rgb, s.a); }\n"
"  if (ovlOn > 0.5) { vec4 o = texelFetch(tOvl, ivec2(pos), 0); col = mix(col, o.rgb, o.a); }\n"
"  frag = vec4(col, 1.0);\n"
"}\n";

static SDL_Window *gw;
static SDL_GLContext gctx;
static GLuint prog, vao, tex_src, tex_ovl, tex_hd, tex_side;
static int side_w, side_h;
static int hd_tw, hd_th;
static int src_tw, src_th, ovl_w, ovl_h;
static GLint u_outSize, u_viewPos, u_viewSize, u_srcSize, u_logSize, u_filt, u_scan, u_curve, u_mask, u_vign, u_bloom, u_ovlOn, u_hdOn, u_sideOn, u_sideOver;

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = p_glCreateShader(type);
    p_glShaderSource(s, 1, &src, NULL); p_glCompileShader(s);
    GLint ok; p_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[2048]; p_glGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "shader: %s\n", log); }
    return s;
}

static GLuint make_tex(int filter)
{
    GLuint t; p_glGenTextures(1, &t); p_glBindTexture(GL_TEXTURE_2D, t);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter); p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

int gl_init(SDL_Window *w)
{
    gw = w;
    gctx = SDL_GL_CreateContext(w);
    if (!gctx) { fprintf(stderr, "OpenGL: %s\n", SDL_GetError()); return 0; }
#define X(r, n, a) p_##n = (r (APIENTRY *) a)SDL_GL_GetProcAddress(#n); if (!p_##n) { fprintf(stderr, "OpenGL: missing %s\n", #n); return 0; }
    GLFUNCS
#undef X
    prog = p_glCreateProgram();
    p_glAttachShader(prog, compile(GL_VERTEX_SHADER, vs_src));
    p_glAttachShader(prog, compile(GL_FRAGMENT_SHADER, fs_src));
    p_glLinkProgram(prog);
    GLint ok; p_glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[2048]; p_glGetProgramInfoLog(prog, sizeof log, NULL, log); fprintf(stderr, "link: %s\n", log); return 0; }
    p_glUseProgram(prog);
#define U(n) u_##n = p_glGetUniformLocation(prog, #n)
    U(outSize); U(viewPos); U(viewSize); U(srcSize); U(logSize); U(filt); U(scan); U(curve); U(mask); U(vign); U(bloom); U(ovlOn); U(hdOn); U(sideOn); U(sideOver);
#undef U
    p_glUniform1i(p_glGetUniformLocation(prog, "tSrc"), 0);
    p_glUniform1i(p_glGetUniformLocation(prog, "tOvl"), 1);
    p_glUniform1i(p_glGetUniformLocation(prog, "tHd"), 2);
    p_glUniform1i(p_glGetUniformLocation(prog, "tSide"), 3);
    p_glGenVertexArrays(1, &vao); p_glBindVertexArray(vao);
    tex_src = make_tex(GL_NEAREST); tex_ovl = make_tex(GL_NEAREST); tex_hd = make_tex(GL_LINEAR); tex_side = make_tex(GL_NEAREST);
    return 1;
}

void gl_set_vsync(int on) { if (gctx) SDL_GL_SetSwapInterval(on ? 1 : 0); }

/* where a frame of fw x fh goes in a window of ow x oh. Every DOS mode is shown
 * at 4:3; a widescreen fight frame is wider in proportion. With widescreen on,
 * 4:3 frames keep the height of the wide ones so nothing jumps. */
void gl_layout(int ow, int oh, int fw, int fh, int *vx, int *vy, int *vw, int *vh)
{
    const settings_t *s = settings_effective();
    /* 640x288: 320 pixel lowres per 288 righe; 320x256 occupano un 4:3 */
    double la = 4.0 / 3.0 * 256.0 / 288.0 * (fw / 640.0) * (288.0 / fh);
    int h, w;
    if (s->aspect == 2) { w = ow; h = oh; }
    else {
        h = oh; w = (int)(h * la + 0.5);
        if (w > ow) { w = ow; h = (int)(w / la + 0.5); }
        if (s->aspect == 1 && h >= fh) { int k = h / fh; h = k * fh; }
        w = (int)(h * la + 0.5);
    }
    *vw = w; *vh = h; *vx = (ow - w) / 2; *vy = (oh - h) / 2;
}

const char *gl_shot_path;
static const uint32_t *side_px; static int side_dirty, side_over;
void gl_set_side(const uint32_t *rgba, int dirty, int over) { side_px = rgba; side_dirty |= dirty; side_over = over; }

void gl_present(const uint32_t *rgb, int tw, int th, int fw, int fh, const uint32_t *ovl, int ovl_dirty,
                const uint32_t *hd, int hd_on, int hd_y0, int hd_y1)
{
    int ow, oh; SDL_GL_GetDrawableSize(gw, &ow, &oh);
    const settings_t *s = settings_effective();
    p_glViewport(0, 0, ow, oh);
    p_glClearColor(0, 0, 0, 1); p_glClear(GL_COLOR_BUFFER_BIT);
    p_glActiveTexture(GL_TEXTURE0); p_glBindTexture(GL_TEXTURE_2D, tex_src);
    if (tw != src_tw || th != src_th) { p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_BGRA, GL_UNSIGNED_BYTE, rgb); src_tw = tw; src_th = th; }
    else if (rgb) p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, tw, th, GL_BGRA, GL_UNSIGNED_BYTE, rgb);
    p_glActiveTexture(GL_TEXTURE0 + 1); p_glBindTexture(GL_TEXTURE_2D, tex_ovl);
    if (ovl) {
        if (ovl_w != ow || ovl_h != oh) { p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ow, oh, 0, GL_RGBA, GL_UNSIGNED_BYTE, ovl); ovl_w = ow; ovl_h = oh; }
        else if (ovl_dirty) p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, ow, oh, GL_RGBA, GL_UNSIGNED_BYTE, ovl);
    }
    /* HD sprite layer: 4x the frame, only the rows that changed */
    p_glActiveTexture(GL_TEXTURE0 + 2); p_glBindTexture(GL_TEXTURE_2D, tex_hd);
    if (hd && (hd_tw != fw * HD_SCALE || hd_th != fh * HD_SCALE)) {
        hd_tw = fw * HD_SCALE; hd_th = fh * HD_SCALE;
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, hd_tw, hd_th, 0, GL_RGBA, GL_UNSIGNED_BYTE, hd);
    } else if (hd && hd_y1 > hd_y0)
        p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, hd_y0, hd_tw, hd_y1 - hd_y0, GL_RGBA, GL_UNSIGNED_BYTE, hd + (size_t)hd_y0 * hd_tw);
    p_glActiveTexture(GL_TEXTURE0 + 3); p_glBindTexture(GL_TEXTURE_2D, tex_side);
    if (side_px && (side_dirty || side_w != ow || side_h != oh)) {
        if (side_w != ow || side_h != oh) { p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ow, oh, 0, GL_RGBA, GL_UNSIGNED_BYTE, side_px); side_w = ow; side_h = oh; }
        else p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, ow, oh, GL_RGBA, GL_UNSIGNED_BYTE, side_px);
        side_dirty = 0;
    }
    int vx, vy, vw, vh; gl_layout(ow, oh, fw, fh, &vx, &vy, &vw, &vh);
    p_glUniform2f(u_outSize, (float)ow, (float)oh);
    p_glUniform2f(u_viewPos, (float)vx, (float)vy); p_glUniform2f(u_viewSize, (float)vw, (float)vh);
    p_glUniform2f(u_srcSize, (float)tw, (float)th); p_glUniform2f(u_logSize, (float)fw, (float)fh);
    p_glUniform1f(u_filt, (float)s->filter); p_glUniform1f(u_scan, s->scanline / 100.0f);
    p_glUniform1f(u_curve, s->curvature / 100.0f * 0.6f); p_glUniform1f(u_mask, s->mask ? 0.35f : 0.0f);
    p_glUniform1f(u_vign, s->vignette ? 0.35f : 0.0f); p_glUniform1f(u_bloom, s->glow ? 1.0f : 0.0f);
    p_glUniform1f(u_ovlOn, ovl ? 1.0f : 0.0f);
    p_glUniform1f(u_hdOn, hd && hd_on ? 1.0f : 0.0f);
    p_glUniform1f(u_sideOn, side_px && side_w == ow && side_h == oh ? 1.0f : 0.0f);
    p_glUniform1f(u_sideOver, side_over ? 1.0f : 0.0f);
    p_glDrawArrays(GL_TRIANGLES, 0, 3);
    if (gl_shot_path) { void gl_screenshot(const char *); gl_screenshot(gl_shot_path); gl_shot_path = NULL; }
    SDL_GL_SwapWindow(gw);
}

/* screenshot of what is on screen (testing / Ctrl+F12) */
void gl_screenshot(const char *path)
{
    int ow, oh; SDL_GL_GetDrawableSize(gw, &ow, &oh);
    uint8_t *buf = malloc((size_t)ow * oh * 4);
    p_glPixelStorei(GL_PACK_ALIGNMENT, 1);
    p_glReadPixels(0, 0, ow, oh, GL_BGRA, GL_UNSIGNED_BYTE, buf);
    FILE *f = fopen(path, "wb");
    if (f) {
        uint32_t sz = 54 + ow * oh * 3; uint8_t hd[54] = { 'B', 'M' };
        memcpy(hd + 2, &sz, 4); hd[10] = 54; hd[14] = 40; memcpy(hd + 18, &ow, 4); memcpy(hd + 22, &oh, 4); hd[26] = 1; hd[28] = 24;
        fwrite(hd, 1, 54, f);
        int rowb = (ow * 3 + 3) & ~3; uint8_t *row = calloc(rowb, 1);
        for (int y = 0; y < oh; y++) { for (int x = 0; x < ow; x++) memcpy(row + x * 3, buf + ((size_t)y * ow + x) * 4, 3); fwrite(row, 1, rowb, f); }
        free(row); fclose(f);
    }
    free(buf);
}
