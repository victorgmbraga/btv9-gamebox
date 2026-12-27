/* SPDX-License-Identifier: GPL-3.0-or-later */
/* O GXM do PS Vita em cima do OpenGL ES 2 (BTV9, Mali-450/lima): so o que o VitaU2 e o vita2d usam.
 * Texturas e alvos sao achados pelo endereco que teriam na memoria do Vita. */
#define _GNU_SOURCE
#include "btv9.h"
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct { const char *name; uint8_t kind, index; uint16_t offset; uint8_t size, count; } Param;
typedef struct { uint32_t id, source; int source_size; const char *name; int frag, floats; const Param *params; const char *glsl; } Prog;
enum { P_ATTRIBUTE, P_UNIFORM, P_SAMPLER };
#include "shaders_gen.h"

#define GXP(sym, name) const uint32_t sym[4] __attribute__((aligned(16))) = {0x00505847u, ID_##name, 0, 0}
GXP(clear_v_gxp_start, clear_v); GXP(clear_f_gxp_start, clear_f);
GXP(color_v_gxp_start, color_v); GXP(color_f_gxp_start, color_f);
GXP(texture_v_gxp_start, texture_v); GXP(texture_f_gxp_start, texture_f);
GXP(texture_tint_f_gxp_start, texture_tint_f);

static const Prog *prog_of(const void *gxp)
{
    const uint32_t *w = gxp;
    if (!w || w[0] != 0x00505847u) return NULL;
    for (int i = 0; i < PROG_COUNT; i++) if (progs[i].id == w[1]) return &progs[i];
    return NULL;
}

/* "Compilar" e achar o texto entre os traduzidos na construcao. */
int nfsu2_shader_compiler_start(void) { return 1; }
void nfsu2_shader_compiler_stop(void) {}
void nfsu2_shader_free(void *p) { free(p); }
int nfsu2_shader_compile(const char *text, int fragment, unsigned char **program, unsigned int *size, char *log, unsigned int log_size)
{
    uint32_t h = 0x811C9DC5u; int n = strlen(text);
    for (int i = 0; i < n; i++) h = (h ^ (uint8_t)text[i]) * 0x01000193u;
    *program = NULL; *size = 0;
    if (log && log_size) log[0] = 0;
    for (int i = 0; i < PROG_COUNT; i++) {
        if (progs[i].source != h || progs[i].source_size != n || progs[i].frag != !!fragment) continue;
        uint32_t *w = aligned_alloc(16, 16);
        w[0] = 0x00505847u; w[1] = progs[i].id; w[2] = w[3] = 0;
        *program = (unsigned char *)w; *size = 16;
        return 0;
    }
    if (log && log_size) snprintf(log, log_size, "shader sem traducao; ");
    return -1;
}

/* ---- Texturas ---- */
enum { T_RGBA, T_BGRA, T_LUM, T_PACKED };
typedef struct {
    const uint8_t *data; uint32_t bytes;      /* a faixa no "Vita" */
    uint16_t w, h; uint8_t kind, mips, used, dirty, rt; GLuint gl; uint32_t sampler;
    uint8_t *levels; uint32_t levels_bytes; GLenum format, type; /* T_PACKED: niveis prontos para o envio */
    uint32_t sent; uint16_t gw, gh;                           /* tamanho no GL (alvos podem ser maiores) */
} Tex;
#define TEX_MAX 16384
static Tex tex[TEX_MAX]; static int tex_top = 1;
static GLuint dead[TEX_MAX]; static int dead_count;
static pthread_mutex_t tex_lock = PTHREAD_MUTEX_INITIALIZER;
typedef struct { uint32_t rec, sampler, format, wh; } TexRef; /* mora dentro de SceGxmTexture */
_Static_assert(sizeof(TexRef) == sizeof(SceGxmTexture), "TexRef");
BtvStats btv9_stats;

static void tex_drop(Tex *t)
{
    if (t->gl && dead_count < TEX_MAX) dead[dead_count++] = t->gl;
    free(t->levels);
    memset(t, 0, sizeof *t);
}

void btv9_memory_freed(const void *base, size_t size)
{
    const uint8_t *b = base;
    btv9_sync();
    pthread_mutex_lock(&tex_lock);
    for (int i = 1; i < tex_top; i++)
        if (tex[i].used && tex[i].data >= b && tex[i].data < b + size) tex_drop(&tex[i]);
    pthread_mutex_unlock(&tex_lock);
}

void btv9_texture_drop(const SceGxmTexture *texture)
{
    uint32_t r = ((const TexRef *)texture)->rec;
    pthread_mutex_lock(&tex_lock);
    if (r && r < TEX_MAX && tex[r].used && !tex[r].rt) tex_drop(&tex[r]);
    pthread_mutex_unlock(&tex_lock);
}

void btv9_touch(const void *data)
{
    pthread_mutex_lock(&tex_lock);
    for (int i = 1; i < tex_top; i++) if (tex[i].used && tex[i].data == data) tex[i].dirty = 1;
    pthread_mutex_unlock(&tex_lock);
}

/* A ficha da textura neste endereco; o que havia por cima da faixa morreu. Chamar com a trava. */
static int tex_place(const void *data, uint32_t bytes, int w, int h, int kind)
{
    const uint8_t *d = data; int found = 0, spare = 0;
    for (int i = 1; i < tex_top; i++) {
        Tex *t = &tex[i];
        if (!t->used) { if (!spare) spare = i; continue; }
        if (t->data == d && t->w == w && t->h == h && t->kind == kind) { found = i; continue; }
        if (t->data < d + bytes && d < t->data + t->bytes) tex_drop(t);
    }
    if (found) { if (!tex[found].rt) tex[found].dirty = 1; return found; }
    if (!spare) { if (tex_top >= TEX_MAX) return 0; spare = tex_top++; }
    Tex *t = &tex[spare];
    memset(t, 0, sizeof *t);
    *t = (Tex){.data = d, .bytes = bytes, .w = w, .h = h, .gw = w, .gh = h, .kind = kind, .mips = 1, .used = 1, .dirty = 1, .sampler = ~0u};
    return spare;
}

/* --- S3TC e paleta: a Mali-450 nao le nenhum dos dois. */
static inline void rgb565(uint16_t c, uint8_t *o) { o[0] = (c >> 11) * 255 / 31; o[1] = ((c >> 5) & 63) * 255 / 63; o[2] = (c & 31) * 255 / 31; }
static void bc_block(const uint8_t *b, int code, uint8_t out[16][4])
{
    const uint8_t *c = code == 1 ? b : b + 8; uint8_t p[4][4];
    uint16_t c0 = c[0] | c[1] << 8, c1 = c[2] | c[3] << 8;
    rgb565(c0, p[0]); rgb565(c1, p[1]); p[0][3] = p[1][3] = p[2][3] = p[3][3] = 255;
    for (int k = 0; k < 3; k++) {
        if (code != 1 || c0 > c1) { p[2][k] = (2 * p[0][k] + p[1][k]) / 3; p[3][k] = (p[0][k] + 2 * p[1][k]) / 3; }
        else { p[2][k] = (p[0][k] + p[1][k]) / 2; p[3][k] = 0; }
    }
    if (code == 1 && c0 <= c1) p[3][3] = 0;
    uint32_t bits = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
    for (int i = 0; i < 16; i++) memcpy(out[i], p[(bits >> (2 * i)) & 3], 4);
    if (code == 3) for (int i = 0; i < 16; i++) out[i][3] = ((b[i / 2] >> (4 * (i & 1))) & 15) * 17;
    if (code == 5) {
        uint8_t a[8] = {b[0], b[1]}; uint64_t ab = 0;
        for (int i = 0; i < 6; i++) ab |= (uint64_t)b[2 + i] << (8 * i);
        if (a[0] > a[1]) for (int i = 1; i < 7; i++) a[i + 1] = ((7 - i) * a[0] + i * a[1]) / 7;
        else { for (int i = 1; i < 5; i++) a[i + 1] = ((5 - i) * a[0] + i * a[1]) / 5; a[6] = 0; a[7] = 255; }
        for (int i = 0; i < 16; i++) out[i][3] = a[(ab >> (3 * i)) & 7];
    }
}

static __thread const uint8_t *p8_palette;
void btv9_p8_palette(const void *palette) { p8_palette = palette; }

static int level_count(int w, int h) { int n = 1; while (w > 1 || h > 1) { w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1; n++; } return n; }

/* Decodifica a cadeia de niveis e completa ate 1x1, que o ES 2 exige. Roda na linha de carga. */
static int packed_texture(const void *data, int code, const uint8_t *src, uint32_t w, uint32_t h, uint32_t mips, uint32_t size)
{
    uint32_t total = 0, lw = w, lh = h, off = 0; int all = level_count(w, h), alpha = 0, solid = 1;
    for (int i = 0; i < all; i++) { total += lw * lh; lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1; }
    uint8_t *rgba = malloc(total * 4), *at = rgba, *prev = NULL; uint32_t pw = 0, ph = 0;
    if (!rgba) return -1;
    lw = w; lh = h;
    if (mips == 1) all = 1;
    for (int l = 0; l < all; l++) {
        if (l < (int)mips) {
            if (code == 8) {
                if (lw * lh > size - off) { free(rgba); return -1; }
                for (uint32_t i = 0; i < lw * lh; i++) memcpy(at + 4 * i, p8_palette + 4 * src[off + i], 4);
                off += lw * lh;
            } else {
                uint32_t bw = (lw + 3) / 4, bh = (lh + 3) / 4, bb = code == 1 ? 8 : 16; uint8_t o[16][4];
                if (bw * bh * bb > size - off) { free(rgba); return -1; }
                for (uint32_t y = 0; y < bh; y++) for (uint32_t x = 0; x < bw; x++) {
                    bc_block(src + off + (y * bw + x) * bb, code, o);
                    for (uint32_t j = 0; j < 4 && y * 4 + j < lh; j++) for (uint32_t i = 0; i < 4 && x * 4 + i < lw; i++)
                        memcpy(at + 4 * ((y * 4 + j) * lw + x * 4 + i), o[j * 4 + i], 4);
                }
                off += bw * bh * bb;
            }
        } else for (uint32_t y = 0; y < lh; y++) for (uint32_t x = 0; x < lw; x++) for (int k = 0; k < 4; k++) {
            uint32_t x0 = x * 2 < pw ? x * 2 : pw - 1, x1 = x0 + 1 < pw ? x0 + 1 : x0, y0 = y * 2 < ph ? y * 2 : ph - 1, y1 = y0 + 1 < ph ? y0 + 1 : y0;
            at[4 * (y * lw + x) + k] = (prev[4 * (y0 * pw + x0) + k] + prev[4 * (y0 * pw + x1) + k] + prev[4 * (y1 * pw + x0) + k] + prev[4 * (y1 * pw + x1) + k] + 2) / 4;
        }
        if (l < (int)mips) for (uint32_t i = 0; i < lw * lh; i++) { uint8_t a = at[4 * i + 3]; if (a != 255) { alpha = 1; if (a) solid = 0; } }
        prev = at; pw = lw; ph = lh; at += 4 * lw * lh;
        lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1;
    }
    uint32_t texels = (at - rgba) / 4, bytes = texels * 4;
    GLenum format = GL_RGBA, type = GL_UNSIGNED_BYTE;
    if (!alpha || (solid && code == 1)) { /* 16 bits: metade da memoria */
        uint16_t *o = (uint16_t *)rgba;
        for (uint32_t i = 0; i < texels; i++) {
            uint8_t r = rgba[4 * i], g = rgba[4 * i + 1], b = rgba[4 * i + 2], a = rgba[4 * i + 3];
            o[i] = alpha ? (r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | a >> 7 : (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
        }
        bytes = texels * 2; format = alpha ? GL_RGBA : GL_RGB; type = alpha ? GL_UNSIGNED_SHORT_5_5_5_1 : GL_UNSIGNED_SHORT_5_6_5;
        uint8_t *less = realloc(rgba, bytes); if (less) rgba = less;
    }
    pthread_mutex_lock(&tex_lock);
    int r = tex_place(data, size, w, h, T_PACKED);
    if (r) { Tex *t = &tex[r]; free(t->levels); t->levels = rgba; t->levels_bytes = bytes; t->format = format; t->type = type; t->mips = all; t->dirty = 1; }
    pthread_mutex_unlock(&tex_lock);
    if (!r) { free(rgba); return -1; }
    return 0;
}
int btv9_ubc_chain(void *d, const uint8_t *s, uint32_t w, uint32_t h, uint32_t mips, uint32_t size, uint32_t block)
{
    return packed_texture(d, block == 8 ? 1 : p8_palette == (void *)3 ? 3 : 5, s, w, h, mips, size);
}
void btv9_ubc_code(int code) { p8_palette = (const uint8_t *)(uintptr_t)code; }
int btv9_p8_chain(void *d, const uint8_t *s, uint32_t w, uint32_t h, uint32_t mips, uint32_t size) { return packed_texture(d, 8, s, w, h, mips, size); }

static int tex_init(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned w, unsigned h, int packed)
{
    TexRef *t = (TexRef *)texture; int kind = T_RGBA, bpp = 4;
    if (!data || !w || !h) return SCE_GXM_ERROR_INVALID_VALUE;
    if (packed) kind = T_PACKED;
    else if (format == SCE_GXM_TEXTURE_FORMAT_U8_RRRR) kind = T_LUM, bpp = 1;
    else if (format == SCE_GXM_TEXTURE_FORMAT_A8R8G8B8) kind = T_BGRA;
    else if (format != SCE_GXM_TEXTURE_FORMAT_A8B8G8R8) { btv9_log("textura: formato 0x%08x sem suporte", format); return SCE_GXM_ERROR_INVALID_VALUE; }
    pthread_mutex_lock(&tex_lock);
    int r = 0;
    if (packed) { for (int i = 1; i < tex_top; i++) if (tex[i].used && tex[i].data == data && tex[i].kind == T_PACKED) r = i; }
    else r = tex_place(data, ((w + 7) & ~7u) * h * bpp, w, h, kind);
    pthread_mutex_unlock(&tex_lock);
    if (!r) return SCE_GXM_ERROR_INVALID_VALUE;
    *t = (TexRef){.rec = r, .sampler = 0, .format = format, .wh = w | h << 16};
    return 0;
}
int sceGxmTextureInitLinear(SceGxmTexture *t, const void *d, SceGxmTextureFormat f, unsigned int w, unsigned int h, unsigned int m) { (void)m; return tex_init(t, d, f, w, h, 0); }
int sceGxmTextureInitSwizzled(SceGxmTexture *t, const void *d, SceGxmTextureFormat f, unsigned int w, unsigned int h, unsigned int m) { (void)m; return tex_init(t, d, f, w, h, 1); }
int sceGxmTextureInitSwizzledArbitrary(SceGxmTexture *t, const void *d, SceGxmTextureFormat f, unsigned int w, unsigned int h, unsigned int m) { (void)m; return tex_init(t, d, f, w, h, 1); }
/* sampler: bits 0-1 min, 2-3 mag, 4 mip, 5-7 U, 8-10 V */
#define FIELD(Set, Get, T, sh, mask, in, out) \
    int Set(SceGxmTexture *t, T v) { TexRef *r = (TexRef *)t; r->sampler = (r->sampler & ~((mask) << (sh))) | ((uint32_t)(in) & (mask)) << (sh); return 0; } \
    T Get(const SceGxmTexture *t) { uint32_t v = (((const TexRef *)t)->sampler >> (sh)) & (mask); return (T)(out); }
FIELD(sceGxmTextureSetMinFilter, sceGxmTextureGetMinFilter, SceGxmTextureFilter, 0, 3u, v, v)
FIELD(sceGxmTextureSetMagFilter, sceGxmTextureGetMagFilter, SceGxmTextureFilter, 2, 3u, v, v)
FIELD(sceGxmTextureSetMipFilter, sceGxmTextureGetMipFilter, SceGxmTextureMipFilter, 4, 1u, v ? 1 : 0, v ? SCE_GXM_TEXTURE_MIP_FILTER_ENABLED : 0)
FIELD(sceGxmTextureSetUAddrMode, sceGxmTextureGetUAddrMode, SceGxmTextureAddrMode, 5, 7u, v, v)
FIELD(sceGxmTextureSetVAddrMode, sceGxmTextureGetVAddrMode, SceGxmTextureAddrMode, 8, 7u, v, v)
int sceGxmTextureSetPalette(SceGxmTexture *t, const void *p) { (void)t; (void)p; return 0; }
int sceGxmTextureSetMipmapCount(SceGxmTexture *t, unsigned int n) { (void)t; (void)n; return 0; }
unsigned int sceGxmTextureGetMipmapCount(const SceGxmTexture *t) { return tex[((const TexRef *)t)->rec].mips; }
int sceGxmTextureValidate(const SceGxmTexture *t) { return ((const TexRef *)t)->rec ? 0 : SCE_GXM_ERROR_INVALID_TEXTURE; }
SceGxmTextureType sceGxmTextureGetType(const SceGxmTexture *t) { return tex[((const TexRef *)t)->rec].kind == T_PACKED ? SCE_GXM_TEXTURE_SWIZZLED : SCE_GXM_TEXTURE_LINEAR; }
SceGxmTextureFormat sceGxmTextureGetFormat(const SceGxmTexture *t) { return ((const TexRef *)t)->format; }
unsigned int sceGxmTextureGetWidth(const SceGxmTexture *t) { return ((const TexRef *)t)->wh & 0xffff; }
unsigned int sceGxmTextureGetHeight(const SceGxmTexture *t) { return ((const TexRef *)t)->wh >> 16; }
void *sceGxmTextureGetPalette(const SceGxmTexture *t) { (void)t; return NULL; }
/* Quem pede o endereco vai escrever nele: a textura sobe de novo no proximo uso. */
void *sceGxmTextureGetData(const SceGxmTexture *t) { Tex *x = &tex[((const TexRef *)t)->rec]; if (!x->rt) x->dirty = x->gl ? 3 : 1; return (void *)x->data; }

static uint32_t present_count = 1;
static void tex_upload(Tex *t)
{
    double t0 = btv9_ms();
    if (!t->gl) glGenTextures(1, &t->gl);
    glBindTexture(GL_TEXTURE_2D, t->gl);
    /* o filtro diz ao Mesa quantos niveis reservar; sem isso ele refaz a textura no 1o uso, relendo a placa */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, t->kind == T_PACKED && t->mips > 1 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR); t->sampler = ~0u;
    if (t->kind == T_PACKED) {
        const uint8_t *p = t->levels; int w = t->w, h = t->h, bpp = t->type == GL_UNSIGNED_BYTE ? 4 : 2;
        glPixelStorei(GL_UNPACK_ALIGNMENT, bpp);
        if (p) for (int l = 0; l < t->mips; l++) {
            glTexImage2D(GL_TEXTURE_2D, l, t->format, w, h, 0, t->format, t->type, p);
            p += w * h * bpp; w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1;
        }
        btv9_stats.upload_bytes += t->levels_bytes;
        free(t->levels); t->levels = NULL;
    } else {
        int bpp = t->kind == T_LUM ? 1 : 4, stride = ((t->w + 7) & ~7) * bpp, row = t->w * bpp;
        const uint8_t *p = t->data; uint8_t *copy = NULL; GLenum f = bpp == 1 ? GL_LUMINANCE : GL_RGBA;
        if (stride != row || t->kind == T_BGRA) {
            copy = malloc(row * t->h);
            for (int y = 0; y < t->h; y++) memcpy(copy + y * row, p + y * stride, row);
            if (t->kind == T_BGRA) for (int i = 0; i < t->w * t->h; i++) { uint8_t b = copy[4 * i]; copy[4 * i] = copy[4 * i + 2]; copy[4 * i + 2] = b; }
            p = copy;
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, f, t->w, t->h, 0, f, GL_UNSIGNED_BYTE, p);
        btv9_stats.upload_bytes += row * t->h;
        free(copy);
    }
    t->dirty--; t->sent = present_count;
    btv9_stats.uploads++; btv9_stats.upload_ms += btv9_ms() - t0;
}

static GLenum wrap_of(uint32_t m) { return m == SCE_GXM_TEXTURE_ADDR_REPEAT ? GL_REPEAT : m == SCE_GXM_TEXTURE_ADDR_MIRROR ? GL_MIRRORED_REPEAT : GL_CLAMP_TO_EDGE; }
static uint32_t bound_rec[8]; static GLuint bound_gl[8];
static void tex_bind(int unit, const TexRef *ref)
{
    Tex *t = &tex[ref->rec];
    if (!t->used) return;
    if (t->kind == T_LUM && !t->rt) t->dirty = 1; /* planos do filme: escritos por outra linha */
    int send = t->dirty && !t->rt && (t->dirty < 3 ? t->sent != present_count || !t->gl : 1);
    if (!send && bound_rec[unit] == ref->rec && bound_gl[unit] == t->gl && t->sampler == ref->sampler) return;
    glActiveTexture(GL_TEXTURE0 + unit);
    if (send) tex_upload(t); else if (bound_rec[unit] != ref->rec || bound_gl[unit] != t->gl) glBindTexture(GL_TEXTURE_2D, t->gl);
    bound_rec[unit] = ref->rec; bound_gl[unit] = t->gl;
    if (t->sampler != ref->sampler) {
        uint32_t s = ref->sampler; int mip = (s >> 4 & 1) && t->mips > 1, lin = (s & 3) != SCE_GXM_TEXTURE_FILTER_POINT;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? (lin ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST) : lin ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (s >> 2 & 3) ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_of(s >> 5 & 7));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_of(s >> 8 & 7));
        t->sampler = s;
    }
}

/* ---- Superficies e cenas ---- */
typedef struct { void *data; uint32_t w, h, stride; } Surf;
int sceGxmColorSurfaceInit(SceGxmColorSurface *s, SceGxmColorFormat f, SceGxmColorSurfaceType ty, SceGxmColorSurfaceScaleMode sc, SceGxmOutputRegisterSize o, unsigned int w, unsigned int h, unsigned int stride, void *data)
{
    (void)f; (void)ty; (void)sc; (void)o;
    memset(s, 0, sizeof *s); *(Surf *)s = (Surf){data, w, h, stride}; return 0;
}
void *sceGxmColorSurfaceGetData(const SceGxmColorSurface *s) { return ((const Surf *)s)->data; }
int sceGxmDepthStencilSurfaceInit(SceGxmDepthStencilSurface *s, SceGxmDepthStencilFormat f, SceGxmDepthStencilSurfaceType ty, unsigned int st, void *d, void *e)
{
    (void)f; (void)ty; (void)st; *s = (SceGxmDepthStencilSurface){.depthData = d, .stencilData = e, .backgroundDepth = 1.0f}; return 0;
}
void sceGxmDepthStencilSurfaceSetBackgroundDepth(SceGxmDepthStencilSurface *s, float d) { s->backgroundDepth = d; }
void sceGxmDepthStencilSurfaceSetForceLoadMode(SceGxmDepthStencilSurface *s, SceGxmDepthStencilForceLoadMode m) { s->zlsControl = (s->zlsControl & ~2u) | m; }
void sceGxmDepthStencilSurfaceSetForceStoreMode(SceGxmDepthStencilSurface *s, SceGxmDepthStencilForceStoreMode m) { s->zlsControl = (s->zlsControl & ~4u) | m; }

typedef struct { const void *data; int depth, rec, y; GLuint fbo, gl; int vx, vy, vw, vh; } Target;
static Target targets[64]; static int target_count;
typedef struct { int w, h; GLuint rb; } Depth;
static Depth depths[16];
static int render_w = 1280, render_h = 720;

typedef struct {
    const struct SceGxmVertexProgram *vp; const struct SceGxmFragmentProgram *fp;
    const uint8_t *stream[8]; TexRef texture[4]; const float *vu, *fu;
    uint32_t depth_func, depth_off; int bias_f, bias_u, clip[5];
    int count; GLenum mode; const uint16_t *indices;
} Draw;
static Draw S; static int in_scene;                       /* o estado que o jogo monta */
static const Draw *D;                                     /* o desenho em execucao na linha do GL */
static struct { Target *target; float sx, sy; int screen; } W; /* screen: a cena vai direto para a tela */

/* ---- A linha do GL: faz o papel do chip grafico do Vita. O jogo so enfileira; ela executa em outro nucleo. ---- */
enum { C_DRAW, C_BEGIN, C_END, C_PRESENT, C_READ, C_QUIT };
typedef struct {
    int op;
    union {
        Draw draw;
        struct { Surf s; int depth, load; float background; } begin;
        struct { SceGxmNotification v, f; } end;
        const void *base;
        struct { const void *base; uint8_t *out; int *w, *h, *result; } read;
    };
} Cmd;
#define QUEUE 8192u
static Cmd queue[QUEUE]; static _Atomic uint32_t head, tail, presents_in, presents_out; static uint32_t next;
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t q_more = PTHREAD_COND_INITIALIZER, q_less = PTHREAD_COND_INITIALIZER;
static _Atomic int sleeping, blocked; static pthread_t worker; static int working;
double btv9_wait_ms;

static void publish(void)
{
    head = next;
    if (sleeping) { pthread_mutex_lock(&q_lock); pthread_cond_signal(&q_more); pthread_mutex_unlock(&q_lock); }
}
#define WAIT_UNTIL(test) do { if (!(test)) { double t0_ = btv9_ms(); publish(); \
    pthread_mutex_lock(&q_lock); blocked++; while (!(test)) pthread_cond_wait(&q_less, &q_lock); blocked--; pthread_mutex_unlock(&q_lock); btv9_wait_ms += btv9_ms() - t0_; } } while (0)
static Cmd *push(int op) { WAIT_UNTIL(next - tail < QUEUE - 1); Cmd *c = &queue[next % QUEUE]; c->op = op; return c; }
static void pushed(int now) { next++; if (now || !(next & 15)) publish(); }
/* Espera a linha do GL esvaziar a fila. */
void btv9_sync(void) { btv9_flush(); if (working && !pthread_equal(pthread_self(), worker)) WAIT_UNTIL(tail == next); }

static GLuint depth_buffer(int w, int h)
{
    for (int i = 0; i < 16; i++) {
        if (depths[i].rb && depths[i].w == w && depths[i].h == h) return depths[i].rb;
        if (depths[i].rb) continue;
        depths[i].w = w; depths[i].h = h; glGenRenderbuffers(1, &depths[i].rb);
        glBindRenderbuffer(GL_RENDERBUFFER, depths[i].rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8_OES, w, h);
        return depths[i].rb;
    }
    return 0;
}

static Target *target_for(const Surf *s, int depth)
{
    for (int i = 0; i < target_count; i++) {
        Target *t = &targets[i];
        if (t->data == s->data && t->depth == depth && tex[t->rec].used && tex[t->rec].rt && tex[t->rec].gl == t->gl) return t;
    }
    pthread_mutex_lock(&tex_lock);
    int r = 0;
    for (int i = 1; i < tex_top; i++) if (tex[i].used && tex[i].kind == T_RGBA && tex[i].data <= (uint8_t *)s->data && (uint8_t *)s->data < tex[i].data + tex[i].bytes && tex[i].w == s->w) r = i;
    if (!r) r = tex_place(s->data, s->stride * s->h * 4, s->w, s->h, T_RGBA);
    Tex *x = &tex[r];
    pthread_mutex_unlock(&tex_lock);
    glActiveTexture(GL_TEXTURE0 + 7);
    if (!x->rt) {
        x->rt = 1; x->dirty = 0; x->sampler = ~0u;
        if (x->w == 960 && x->h == 544) { x->gw = render_w; x->gh = render_h; }
        else if (x->w == 480 && x->h == 272 && !getenv("BTV9_SLOW")) { x->gw = 240; x->gh = 136; } /* o brilho, ja borrado, em metade do tamanho */
        if (!x->gl) glGenTextures(1, &x->gl);
        glBindTexture(GL_TEXTURE_2D, x->gl); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x->gw, x->gh, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    int slot = -1;
    for (int i = 0; i < target_count; i++) if (targets[i].data == s->data && targets[i].depth == depth) { slot = i; glDeleteFramebuffers(1, &targets[i].fbo); }
    if (slot < 0) { if (target_count == 64) return NULL; slot = target_count++; }
    Target *t = &targets[slot]; int row = ((uint8_t *)s->data - x->data) / (s->stride * 4);
    *t = (Target){.data = s->data, .depth = depth, .rec = r, .gl = x->gl};
    t->vw = x->gw; t->vh = x->h == s->h ? x->gh : (int)s->h; t->vy = row;
    glGenFramebuffers(1, &t->fbo); glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, x->gl, 0);
    if (depth) { GLuint rb = depth_buffer(x->gw, x->gh); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb); }
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) btv9_log("alvo %dx%d incompleto: 0x%x", x->gw, x->gh, st);
    glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    btv9_log("alvo %ux%u em %dx%d, linha %d, profundidade %d", s->w, s->h, x->gw, x->gh, t->vy, depth);
    return t;
}

/* ---- Programas ---- */
struct SceGxmVertexProgram { const Prog *prog; int attributes, streams; SceGxmVertexAttribute a[8]; SceGxmVertexStream s[8]; };
struct SceGxmFragmentProgram { const Prog *prog; int blend; GLenum eq[2], f[4]; uint8_t mask; };
typedef struct { const Prog *v, *f; GLuint gl; GLint at[2][16], flip; int screen; float shadow[2][128]; int known; } Linked;
static Linked linked[96]; static int linked_count;

int sceGxmProgramCheck(const SceGxmProgram *p) { return prog_of(p) ? 0 : SCE_GXM_ERROR_INVALID_VALUE; }
const SceGxmProgramParameter *sceGxmProgramFindParameterByName(const SceGxmProgram *p, const char *name)
{
    const Prog *g = prog_of(p);
    if (g) for (const Param *q = g->params; q->name; q++) if (!strcmp(q->name, name)) return (const SceGxmProgramParameter *)q;
    return NULL;
}
unsigned int sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *p) { return ((const Param *)p)->index; }
int sceGxmShaderPatcherCreate(const SceGxmShaderPatcherParams *p, SceGxmShaderPatcher **out) { static int x; (void)p; *out = (void *)&x; return 0; }
int sceGxmShaderPatcherDestroy(SceGxmShaderPatcher *p) { (void)p; return 0; }
int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *p, const SceGxmProgram *g, SceGxmShaderPatcherId *id) { (void)p; *id = (void *)prog_of(g); return *id ? 0 : SCE_GXM_ERROR_INVALID_VALUE; }
int sceGxmShaderPatcherUnregisterProgram(SceGxmShaderPatcher *p, SceGxmShaderPatcherId id) { (void)p; (void)id; return 0; }
int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *p, SceGxmVertexProgram *v) { (void)p; (void)v; return 0; }
int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *p, SceGxmFragmentProgram *f) { (void)p; (void)f; return 0; }
int sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *p, SceGxmShaderPatcherId id, const SceGxmVertexAttribute *a, unsigned int na, const SceGxmVertexStream *s, unsigned int ns, SceGxmVertexProgram **out)
{
    (void)p; if (!id || na > 8 || ns > 8) return SCE_GXM_ERROR_INVALID_VALUE;
    SceGxmVertexProgram *v = calloc(1, sizeof *v);
    v->prog = (const Prog *)id; v->attributes = na; v->streams = ns;
    memcpy(v->a, a, na * sizeof *a); memcpy(v->s, s, ns * sizeof *s);
    *out = v; return 0;
}
static GLenum factor(int f)
{
    static const GLenum t[] = {GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_SRC_ALPHA_SATURATE};
    return f < 11 ? t[f] : GL_ONE;
}
static GLenum equation(int f) { return f == SCE_GXM_BLEND_FUNC_SUBTRACT ? GL_FUNC_SUBTRACT : f == SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD; }
int sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *p, SceGxmShaderPatcherId id, SceGxmOutputRegisterFormat o, SceGxmMultisampleMode m, const SceGxmBlendInfo *b, const SceGxmProgram *v, SceGxmFragmentProgram **out)
{
    (void)p; (void)o; (void)m; (void)v; if (!id) return SCE_GXM_ERROR_INVALID_VALUE;
    SceGxmFragmentProgram *f = calloc(1, sizeof *f);
    f->prog = (const Prog *)id; f->mask = SCE_GXM_COLOR_MASK_ALL;
    if (b) {
        f->mask = b->colorMask; f->blend = b->colorFunc || b->alphaFunc;
        f->eq[0] = equation(b->colorFunc); f->eq[1] = equation(b->alphaFunc);
        f->f[0] = b->colorFunc ? factor(b->colorSrc) : GL_ONE; f->f[1] = b->colorFunc ? factor(b->colorDst) : GL_ZERO;
        f->f[2] = b->alphaFunc ? factor(b->alphaSrc) : GL_ONE; f->f[3] = b->alphaFunc ? factor(b->alphaDst) : GL_ZERO;
    }
    *out = f; return 0;
}

/* Versoes a mao dos shaders que cobrem a tela: a cor da luz e da tinta, que so varia por vertice, sai da conta por pixel
 * (5 instrucoes viram 2 na Mali-450). O recorte em 0..1 fica por conta do proprio alvo de 8 bits. */
#define LIT_VS(extra, body) "attribute vec3 aPosition;\nattribute vec2 aTexcoord;\nattribute vec4 aLight;\nuniform mat4 wvp;\nuniform mediump vec4 uTint;\n" extra \
    "varying vec2 v_TEXCOORD0;\nvarying vec4 v_TEXCOORD1;\nvoid main()\n{\n    gl_Position = wvp * vec4(aPosition, 1.0);\n    v_TEXCOORD0 = aTexcoord;\n" body \
    "    gl_Position.y = -gl_Position.y;\n}\n"
#define LIT_FS "precision mediump float;\nvarying vec2 v_TEXCOORD0;\nvarying vec4 v_TEXCOORD1;\nuniform sampler2D tex;\n"
static const struct { uint32_t v, f; const char *vs, *fs; } quick[] = {
    {ID_world_lit_v, ID_world_lit_f,
     LIT_VS("", "    v_TEXCOORD1 = vec4(2.0 * aLight.rgb * uTint.rgb, aLight.a * uTint.a);\n"),
     LIT_FS "void main() { gl_FragColor = texture2D(tex, v_TEXCOORD0) * v_TEXCOORD1; }\n"},
    {ID_world_lit_v, ID_world_cutout_f,
     LIT_VS("", "    v_TEXCOORD1 = vec4(2.0 * aLight.rgb * uTint.rgb, aLight.a);\n"),
     LIT_FS "uniform vec4 uTint;\nvoid main() { vec4 c = texture2D(tex, v_TEXCOORD0) * v_TEXCOORD1; if (c.a <= 0.37254902) discard; gl_FragColor = vec4(c.rgb, c.a * uTint.a); }\n"},
    {ID_world_beam_v, ID_world_beam_f,
     LIT_VS("uniform mat4 uBeam;\nvarying vec4 v_TEXCOORD2;\n", "    v_TEXCOORD2 = uBeam * vec4(aPosition, 1.0);\n    v_TEXCOORD1 = vec4(2.0 * aLight.rgb * uTint.rgb, aLight.a * uTint.a);\n"),
     LIT_FS "varying vec4 v_TEXCOORD2;\nuniform sampler2D headlights;\nuniform sampler2D clip;\nuniform vec4 uColour;\n"
     "void main() {\n vec3 beam = texture2D(headlights, v_TEXCOORD2.xy / max(v_TEXCOORD2.w, 0.001)).rgb;\n"
     " float fall = 2.0 * texture2D(clip, vec2(uColour.w * v_TEXCOORD2.w + 0.5, 0.5)).r;\n"
     " gl_FragColor = texture2D(tex, v_TEXCOORD0) * vec4(v_TEXCOORD1.rgb + beam * uColour.rgb * fall, v_TEXCOORD1.a); }\n"},
};
static GLuint shader(GLenum kind, const Prog *p, const char *own)
{
    GLuint s = glCreateShader(kind); GLint ok; const char *text = own ? own : p->glsl, *y = kind == GL_VERTEX_SHADER ? strstr(text, "gl_Position.y = -gl_Position.y;") : NULL;
    if (y) { /* na tela a linha 0 fica embaixo; nos alvos, em cima */
        const char *parts[] = {"uniform float btv9_y;\n", text, "gl_Position.y *= btv9_y;", y + 32}; GLint n[] = {-1, y - text, -1, -1};
        glShaderSource(s, 4, parts, n);
    } else glShaderSource(s, 1, &text, NULL); glCompileShader(s); glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[2048]; glGetShaderInfoLog(s, sizeof log, NULL, log); btv9_log("shader %s: %s\n%s", p->name, log, text); }
    return s;
}
static Linked *link_programs(const Prog *v, const Prog *f)
{
    for (int i = 0; i < linked_count; i++) if (linked[i].v == v && linked[i].f == f) return &linked[i];
    if (linked_count == 96) return NULL;
    Linked *l = &linked[linked_count++]; GLint ok; double t0 = btv9_ms();
    l->v = v; l->f = f; l->gl = glCreateProgram();
    const char *vs = NULL, *fs = NULL;
    if (!getenv("BTV9_SLOW")) for (unsigned i = 0; i < sizeof quick / sizeof *quick; i++) if (quick[i].v == v->id && quick[i].f == f->id) { vs = quick[i].vs; fs = quick[i].fs; }
    glAttachShader(l->gl, shader(GL_VERTEX_SHADER, v, vs)); glAttachShader(l->gl, shader(GL_FRAGMENT_SHADER, f, fs));
    for (const Param *q = v->params; q->name; q++) if (q->kind == P_ATTRIBUTE) glBindAttribLocation(l->gl, q->index, q->name);
    glLinkProgram(l->gl); glGetProgramiv(l->gl, GL_LINK_STATUS, &ok);
    if (!ok) { char log[2048]; glGetProgramInfoLog(l->gl, sizeof log, NULL, log); btv9_log("programa %s+%s: %s", v->name, f->name, log); }
    glUseProgram(l->gl); l->flip = glGetUniformLocation(l->gl, "btv9_y"); l->screen = -1;
    for (int side = 0; side < 2; side++) { const Prog *p = side ? f : v; int i = 0; for (const Param *q = p->params; q->name; q++, i++) {
        l->at[side][i] = q->kind == P_ATTRIBUTE ? -1 : glGetUniformLocation(l->gl, q->name);
        if (q->kind == P_SAMPLER) glUniform1i(l->at[side][i], q->index);
    } }
    btv9_log("programa %s+%s em %.0f ms", v->name, f->name, btv9_ms() - t0);
    return l;
}
static void uniforms(Linked *l, int side, const float *u)
{
    const Prog *p = side ? l->f : l->v; int i = 0, first = !(l->known & 1 << side);
    if (!u || !p->floats) return;
    if (!first && !memcmp(l->shadow[side], u, p->floats * 4)) return;
    for (const Param *q = p->params; q->name; q++, i++) {
        if (q->kind != P_UNIFORM) continue;
        const float *v = u + q->offset; int bytes = q->size * q->count * 4;
        if (!first && !memcmp(l->shadow[side] + q->offset, v, bytes)) continue;
        switch (q->size) {
        case 16: glUniformMatrix4fv(l->at[side][i], q->count, GL_FALSE, v); break;
        case 4: glUniform4fv(l->at[side][i], q->count, v); break;
        case 3: glUniform3fv(l->at[side][i], q->count, v); break;
        case 2: glUniform2fv(l->at[side][i], q->count, v); break;
        default: glUniform1fv(l->at[side][i], q->count, v);
        }
    }
    memcpy(l->shadow[side], u, p->floats * 4); l->known |= 1 << side;
}

/* ---- Contexto ---- */
#define RING 12288
static float ring[RING][128]; static int ring_at;
static float *reserve(void) { ring_at = (ring_at + 1) % RING; return ring[ring_at]; }
int sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *c, void **out) { (void)c; *out = S.vu = reserve(); return 0; }
int sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *c, void **out) { (void)c; *out = S.fu = reserve(); return 0; }
int sceGxmSetVertexDefaultUniformBuffer(SceGxmContext *c, const void *b) { (void)c; S.vu = (float *)b; return 0; }
int sceGxmSetFragmentDefaultUniformBuffer(SceGxmContext *c, const void *b) { (void)c; S.fu = (float *)b; return 0; }
int sceGxmSetUniformDataF(void *b, const SceGxmProgramParameter *p, unsigned int off, unsigned int n, const float *src) { memcpy((float *)b + ((const Param *)p)->offset + off, src, n * 4); return 0; }

/* Desenhos seguidos com o mesmo estado e vertices em sequencia viram um so: na Mali cada chamada custa caro. */
static Draw B;
void btv9_flush(void)
{
    if (!B.count) return;
    push(C_DRAW)->draw = B; B.count = 0; pushed(0);
}

/* O que ja esta no GL; quem mexe por fora chama gl_forget. */
static struct { int depth, func, write, blend, mask, bf, bu, clip[5]; const Target *target; GLenum eq[2], f[4]; GLuint prog; } g;
static struct { const void *stream[8]; int stride[8]; const struct SceGxmVertexProgram *vp; int ok; } arrays;
static void gl_forget(void) { memset(&g, 0xff, sizeof g); g.bf = g.bu = 0x7fffffff; arrays.ok = 0; }
static void state_apply(void)
{
    static const GLenum funcs[] = {GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS};
    const SceGxmFragmentProgram *f = D->fp;
    int depth = W.target->depth && !W.screen, write = depth && !D->depth_off;
    if (g.write != write) { g.write = write; glDepthMask(write); }
    if (g.depth != depth) { g.depth = depth; if (depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST); }
    if (g.func != (int)D->depth_func) { g.func = D->depth_func; glDepthFunc(funcs[D->depth_func >> 22 & 7]); }
    if (g.bf != D->bias_f || g.bu != D->bias_u) {
        g.bf = D->bias_f; g.bu = D->bias_u;
        if (g.bf || g.bu) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(g.bf, g.bu); } else glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (g.blend != f->blend) { g.blend = f->blend; if (f->blend) glEnable(GL_BLEND); else glDisable(GL_BLEND); }
    if (f->blend) {
        if (memcmp(g.eq, f->eq, sizeof g.eq)) { memcpy(g.eq, f->eq, sizeof g.eq); glBlendEquationSeparate(f->eq[0], f->eq[1]); }
        if (memcmp(g.f, f->f, sizeof g.f)) { memcpy(g.f, f->f, sizeof g.f); glBlendFuncSeparate(f->f[0], f->f[1], f->f[2], f->f[3]); }
    }
    if (g.mask != f->mask) { g.mask = f->mask; glColorMask(!!(f->mask & SCE_GXM_COLOR_MASK_R), !!(f->mask & SCE_GXM_COLOR_MASK_G), !!(f->mask & SCE_GXM_COLOR_MASK_B), !!(f->mask & SCE_GXM_COLOR_MASK_A)); }
    if (g.target != W.target || memcmp(g.clip, D->clip, sizeof g.clip)) {
        const Target *t = W.target; g.target = t; memcpy(g.clip, D->clip, sizeof g.clip);
        if (D->clip[0]) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(t->vx + D->clip[1] * W.sx, W.screen ? t->vh - (D->clip[4] + 1) * W.sy : t->vy + D->clip[2] * W.sy, (D->clip[3] - D->clip[1] + 1) * W.sx, (D->clip[4] - D->clip[2] + 1) * W.sy);
        } else glDisable(GL_SCISSOR_TEST);
    }
}

static void full_clear(const float *c)
{
    gl_forget();
    glColorMask(1, 1, 1, 1); glClearColor(c[0], c[1], c[2], c[3]);
    GLbitfield bits = GL_COLOR_BUFFER_BIT;
    if (W.target->depth && !W.screen && !D->depth_off && D->depth_func >= SCE_GXM_DEPTH_FUNC_LESS_EQUAL) { glDepthMask(1); glClearDepthf(1.0f); bits |= GL_DEPTH_BUFFER_BIT; }
    int whole = W.target->vh == tex[W.target->rec].gh;
    if (whole) glDisable(GL_SCISSOR_TEST); else { glEnable(GL_SCISSOR_TEST); glScissor(W.target->vx, W.target->vy, W.target->vw, W.target->vh); }
    glClear(bits);
}

static int dumping, dump_n;
static void draw_run(void)
{
    static int enabled;
    int count = D->count;
    if (!W.target) return;
    const SceGxmVertexProgram *v = D->vp;
    btv9_stats.draws++; btv9_stats.vertices += count;
    if (D->fp->prog->id == ID_clear_f && !D->fp->blend && D->fp->mask == SCE_GXM_COLOR_MASK_ALL && !D->clip[0]) { full_clear(D->fu); return; }
    Linked *l = link_programs(v->prog, D->fp->prog);
    if (!l) return;
    if (dumping) btv9_log("  %s+%s n %d prof 0x%x grava %d mistura %d mascara %x", v->prog->name, D->fp->prog->name, count, D->depth_func >> 22, !D->depth_off, D->fp->blend, D->fp->mask);
    if (g.prog != l->gl) { glUseProgram(l->gl); g.prog = l->gl; }
    if (l->screen != W.screen) { l->screen = W.screen; glUniform1f(l->flip, W.screen ? 1.0f : -1.0f); }
    state_apply();
    uniforms(l, 0, D->vu); uniforms(l, 1, D->fu);
    for (const Param *q = D->fp->prog->params; q->name; q++) if (q->kind == P_SAMPLER) { pthread_mutex_lock(&tex_lock); tex_bind(q->index, &D->texture[q->index]); pthread_mutex_unlock(&tex_lock); }
    /* mesmos buffers do desenho anterior, so mais adiante: basta mudar o primeiro vertice */
    int first = -1;
    if (arrays.ok && arrays.vp == v && !D->indices) {
        for (int i = 0; i < v->streams; i++) {
            long d = D->stream[i] - (const uint8_t *)arrays.stream[i]; int st = arrays.stride[i], n = d / st;
            if (d < 0 || d % st || (first >= 0 && n != first) || !btv9_vbo_same(arrays.stream[i], D->stream[i], (size_t)count * st)) { first = -1; break; }
            first = n;
        }
        if (first >= 0) { btv9_stats.reused++; glDrawArrays(D->mode, first, count); return; }
    }
    int mask = 0, all = !D->indices; long at[8]; int last = -1;
    for (int i = 0; i < v->attributes; i++) {
        const SceGxmVertexAttribute *a = &v->a[i]; GLenum ty = GL_FLOAT; GLboolean norm = GL_FALSE;
        switch (a->format) {
        case SCE_GXM_ATTRIBUTE_FORMAT_U8N: norm = GL_TRUE; /* fallthrough */ case SCE_GXM_ATTRIBUTE_FORMAT_U8: ty = GL_UNSIGNED_BYTE; break;
        case SCE_GXM_ATTRIBUTE_FORMAT_S8N: norm = GL_TRUE; /* fallthrough */ case SCE_GXM_ATTRIBUTE_FORMAT_S8: ty = GL_BYTE; break;
        case SCE_GXM_ATTRIBUTE_FORMAT_U16N: norm = GL_TRUE; /* fallthrough */ case SCE_GXM_ATTRIBUTE_FORMAT_U16: ty = GL_UNSIGNED_SHORT; break;
        case SCE_GXM_ATTRIBUTE_FORMAT_S16N: norm = GL_TRUE; /* fallthrough */ case SCE_GXM_ATTRIBUTE_FORMAT_S16: ty = GL_SHORT; break;
        default: break;
        }
        mask |= 1 << a->regIndex;
        if (!(enabled & 1 << a->regIndex)) glEnableVertexAttribArray(a->regIndex);
        if (last != a->streamIndex) { last = a->streamIndex; if (D->indices) btv9_vbo_none(), at[last] = -1; else at[last] = btv9_vbo_bind(D->stream[last], (size_t)count * v->s[last].stride); all &= at[last] >= 0; }
        glVertexAttribPointer(a->regIndex, a->componentCount, ty, norm, v->s[last].stride, at[last] < 0 ? D->stream[last] + a->offset : (const uint8_t *)(at[last] + a->offset));
    }
    for (int i = 0; i < 8; i++) if ((enabled & ~mask) & 1 << i) glDisableVertexAttribArray(i);
    enabled = mask; arrays.ok = all; arrays.vp = v;
    if (all) for (int i = 0; i < v->streams; i++) { arrays.stream[i] = D->stream[i]; arrays.stride[i] = v->s[i].stride; }
    if (D->indices) glDrawElements(D->mode, count, GL_UNSIGNED_SHORT, D->indices);
    else glDrawArrays(D->mode, 0, count);
}

#define CHANGE(field, value) do { if ((field) != (value)) { btv9_flush(); (field) = (value); } } while (0)
void sceGxmSetVertexProgram(SceGxmContext *c, const SceGxmVertexProgram *p) { (void)c; CHANGE(S.vp, p); }
void sceGxmSetFragmentProgram(SceGxmContext *c, const SceGxmFragmentProgram *p) { (void)c; CHANGE(S.fp, p); }
void sceGxmSetFrontDepthFunc(SceGxmContext *c, SceGxmDepthFunc f) { (void)c; CHANGE(S.depth_func, f); }
void sceGxmSetBackDepthFunc(SceGxmContext *c, SceGxmDepthFunc f) { (void)c; (void)f; }
void sceGxmSetFrontDepthWriteEnable(SceGxmContext *c, SceGxmDepthWriteMode m) { (void)c; CHANGE(S.depth_off, m); }
void sceGxmSetBackDepthWriteEnable(SceGxmContext *c, SceGxmDepthWriteMode m) { (void)c; (void)m; }
void sceGxmSetFrontDepthBias(SceGxmContext *c, int f, int u) { (void)c; CHANGE(S.bias_f, f); CHANGE(S.bias_u, u); }
void sceGxmSetBackDepthBias(SceGxmContext *c, int f, int u) { (void)c; (void)f; (void)u; }
void sceGxmSetFrontPolygonMode(SceGxmContext *c, SceGxmPolygonMode m) { (void)c; (void)m; }
void sceGxmSetBackPolygonMode(SceGxmContext *c, SceGxmPolygonMode m) { (void)c; (void)m; }
void sceGxmSetFrontStencilRef(SceGxmContext *c, unsigned int r) { (void)c; (void)r; }
void sceGxmSetFrontStencilFunc(SceGxmContext *c, SceGxmStencilFunc f, SceGxmStencilOp a, SceGxmStencilOp b, SceGxmStencilOp d, unsigned char x, unsigned char y) { (void)c; (void)f; (void)a; (void)b; (void)d; (void)x; (void)y; }
void sceGxmSetRegionClip(SceGxmContext *c, SceGxmRegionClipMode m, unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    int v[5] = {m == SCE_GXM_REGION_CLIP_OUTSIDE, x0, y0, x1, y1}; (void)c;
    if (!v[0]) memset(v, 0, sizeof v);
    if (memcmp(v, S.clip, sizeof v)) { btv9_flush(); memcpy(S.clip, v, sizeof v); }
}
int sceGxmSetFragmentTexture(SceGxmContext *c, unsigned int unit, const SceGxmTexture *t)
{
    (void)c; if (unit >= 4) return SCE_GXM_ERROR_INVALID_VALUE;
    if (memcmp(&S.texture[unit], t, sizeof(TexRef))) { btv9_flush(); memcpy(&S.texture[unit], t, sizeof(TexRef)); }
    return 0;
}
int sceGxmSetVertexStream(SceGxmContext *c, unsigned int i, const void *d) { (void)c; if (i >= 8) return SCE_GXM_ERROR_INVALID_VALUE; S.stream[i] = d; return 0; }

extern const uint16_t *vita2d_get_linear_indices(void);
int sceGxmDraw(SceGxmContext *c, SceGxmPrimitiveType prim, SceGxmIndexFormat f, const void *indices, unsigned int count)
{
    static const GLenum modes[] = {GL_TRIANGLES, GL_LINES, GL_POINTS, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN, GL_TRIANGLES};
    (void)c; (void)f;
    if (!in_scene) return SCE_GXM_ERROR_NOT_WITHIN_SCENE;
    if (!S.vp || !S.fp || !count) return 0;
    const uint16_t *own = indices == vita2d_get_linear_indices() ? NULL : indices;
    btv9_stats.calls++;
    if (B.count && B.mode == GL_TRIANGLES && prim == SCE_GXM_PRIMITIVE_TRIANGLES && B.count % 3 == 0 && count % 3 == 0) {
        int same = 1;
        if (own || B.indices) {
            same = own && B.indices && own == B.indices + B.count;
            for (int i = 0; same && i < S.vp->streams; i++) same = S.stream[i] == B.stream[i];
        } else for (int i = 0; same && i < S.vp->streams; i++) same = S.stream[i] == B.stream[i] + (size_t)B.count * S.vp->s[i].stride;
        if (same && S.vu != B.vu) same = !memcmp(S.vu, B.vu, S.vp->prog->floats * 4);
        if (same && S.fu != B.fu && S.fp->prog->floats) same = S.fu && B.fu && !memcmp(S.fu, B.fu, S.fp->prog->floats * 4);
        if (same) { B.count += count; return 0; }
    }
    btv9_flush();
    B = S; B.count = count; B.mode = modes[prim >> 26 & 7]; B.indices = own;
    return 0;
}

int sceGxmBeginScene(SceGxmContext *c, unsigned int flags, const SceGxmRenderTarget *rt, const SceGxmValidRegion *vr, SceGxmSyncObject *vs, SceGxmSyncObject *fs, const SceGxmColorSurface *color, const SceGxmDepthStencilSurface *ds)
{
    (void)c; (void)flags; (void)rt; (void)vr; (void)vs; (void)fs;
    if (in_scene) return SCE_GXM_ERROR_WITHIN_SCENE;
    in_scene = 1; memset(S.clip, 0, sizeof S.clip);
    Cmd *q = push(C_BEGIN);
    q->begin.s = *(const Surf *)color; q->begin.depth = ds != NULL;
    q->begin.load = ds && (ds->zlsControl & 2u); q->begin.background = ds ? ds->backgroundDepth : 1.0f;
    pushed(0); btv9_stats.scenes++;
    return 0;
}
static void screen_quad(const Tex *x, int w, int h);
/* A ultima cena do quadro (brilho, placar) recomeca sobre a imagem da cidade: ela vai direto para a tela, sem a copia final.
 * Qual e a ultima se sabe pelo quadro anterior; se errar, o modo descansa por 120 quadros. */
static struct { int n, last, wrong; const void *first; } frame_plan = {.last = -1};
static void begin_run(const Cmd *q)
{
    const Surf *s = &q->begin.s; Target *t = target_for(s, q->begin.depth); int n = frame_plan.n++;
    if (W.screen) { W.screen = 0; frame_plan.wrong = 120; }
    W.target = t; gl_forget(); if (!t) return;
    if (n && n == frame_plan.last && !frame_plan.wrong && s->data == frame_plan.first && !q->begin.load && !dumping) {
        int w, h; btv9_video_size(&w, &h); const Tex *x = &tex[t->rec];
        if (x->gw == w && x->gh == h && t->vh == h) {
            W.screen = 1; W.sx = (float)w / s->w; W.sy = (float)h / s->h;
            glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, w, h); screen_quad(x, w, h); gl_forget();
            return;
        }
    }
    if (s->w == 960 && s->h == 544 && !frame_plan.first) frame_plan.first = s->data;
    W.sx = (float)t->vw / s->w; W.sy = (float)t->vh / s->h;
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo); glViewport(t->vx, t->vy, t->vw, t->vh);
    if (q->begin.depth && !q->begin.load) {
        glDepthMask(1); glClearDepthf(q->begin.background);
        if (t->vh == tex[t->rec].gh) glDisable(GL_SCISSOR_TEST); else { glEnable(GL_SCISSOR_TEST); glScissor(t->vx, t->vy, t->vw, t->vh); }
        glClear(GL_DEPTH_BUFFER_BIT);
    }
}
/* Diagnostico: com BTV9_DEBUG e um arquivo `dump` na pasta, o proximo quadro sai cena a cena em dump-NN.ppm. */
static void dump_scene(void)
{
    const Target *t = W.target; if (!t) return; int w = t->vw, h = t->vh; uint8_t *p = malloc(w * h * 4); char name[32];
    glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(t->vx, t->vy, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p);
    snprintf(name, sizeof name, "f/dump-%02d.ppm", dump_n); FILE *f = fopen(name, "wb");
    btv9_log("cena %d: %dx%d fundo %d base %p", dump_n++, w, h, t->depth, t->data);
    if (f) { fprintf(f, "P6 %d %d 255\n", w, h); for (int i = 0; i < w * h; i++) fwrite(p + i * 4, 1, 3, f); fclose(f); }
    free(p);
}
int sceGxmEndScene(SceGxmContext *c, const SceGxmNotification *v, const SceGxmNotification *f)
{
    (void)c; if (!in_scene) return SCE_GXM_ERROR_NOT_WITHIN_SCENE;
    btv9_flush(); in_scene = 0;
    Cmd *q = push(C_END); memset(&q->end, 0, sizeof q->end);
    if (v) q->end.v = *v;
    if (f) q->end.f = *f;
    pushed(1);
    return 0;
}
static void present_run(const void *base); static int read_run(const Cmd *q);
/* BTV9_GPU=1: tempo de cada cena, esperando a placa (mais lento que o normal). */
static int timing; static double scene_ms[24][2], scene_from; static int scene_n, timed_frames;
static void scene_time(void)
{
    double a = btv9_ms(); glFinish(); double b = btv9_ms();
    if (scene_n < 24) { scene_ms[scene_n][0] += a - scene_from; scene_ms[scene_n][1] += b - a; }
    scene_n++; scene_from = btv9_ms();
}
static void frame_time(void)
{
    scene_n = 0;
    if (++timed_frames == 60) {
        char line[400]; int n = 0;
        for (int i = 0; i < 24; i++) if (scene_ms[i][0] + scene_ms[i][1] > 0) n += snprintf(line + n, sizeof line - n, " %d:%.1f+%.1f", i, scene_ms[i][0] / 60, scene_ms[i][1] / 60);
        btv9_log("cenas (envio+placa ms)%s", line); memset(scene_ms, 0, sizeof scene_ms); timed_frames = 0;
    }
    scene_from = btv9_ms();
}
static void *worker_main(void *x)
{
    (void)x; timing = getenv("BTV9_GPU") != NULL; pthread_setname_np(pthread_self(), "btv9-gl"); btv9_gl_current(1);
    for (;;) {
        if (tail == head) {
            pthread_mutex_lock(&q_lock); sleeping = 1;
            while (tail == head) pthread_cond_wait(&q_more, &q_lock);
            sleeping = 0; pthread_mutex_unlock(&q_lock);
        }
        const Cmd *q = &queue[tail % QUEUE]; int op = q->op;
        switch (op) {
        case C_DRAW: D = &q->draw; draw_run(); break;
        case C_BEGIN: begin_run(q); break;
        case C_END:
            if (dumping) dump_scene();
            if (timing) scene_time();
            if (q->end.v.address) *q->end.v.address = q->end.v.value;
            if (q->end.f.address) *q->end.f.address = q->end.f.value;
            break;
        case C_PRESENT: if (timing) glFinish(); present_run(q->base); if (timing) { glFinish(); frame_time(); } presents_out++; break;
        case C_READ: *q->read.result = read_run(q); break;
        case C_QUIT: btv9_gl_current(0); break;
        }
        tail++;
        if (blocked && (op != C_DRAW || !(tail & 255) || tail == head)) { pthread_mutex_lock(&q_lock); pthread_cond_broadcast(&q_less); pthread_mutex_unlock(&q_lock); }
        if (op == C_QUIT) return NULL;
    }
}
void btv9_worker_stop(void)
{
    if (!working || pthread_equal(pthread_self(), worker)) return;
    btv9_flush(); push(C_QUIT); pushed(1); pthread_join(worker, NULL); working = 0;
}

/* ---- Tela ---- */
static SceGxmDisplayQueueCallback *display_callback;
int sceGxmInitialize(const SceGxmInitializeParams *p)
{
    display_callback = p->displayQueueCallback;
    const char *r = getenv("BTV9_RENDER"); if (r) sscanf(r, "%dx%d", &render_w, &render_h);
    S.depth_func = SCE_GXM_DEPTH_FUNC_LESS_EQUAL;
    if (btv9_video_open() < 0) return -1;
    btv9_log("GL %s | %s | desenho em %dx%d", glGetString(GL_RENDERER), glGetString(GL_VERSION), render_w, render_h);
    btv9_gl_current(0); working = !pthread_create(&worker, NULL, worker_main, NULL);
    return working ? 0 : -1;
}
int sceGxmVshInitialize(const SceGxmInitializeParams *p) { return sceGxmInitialize(p); }
int sceGxmTerminate(void) { return 0; }
int sceGxmDisplayQueueAddEntry(SceGxmSyncObject *o, SceGxmSyncObject *n, const void *data) { (void)o; (void)n; if (display_callback) display_callback(data); return 0; }
int sceGxmDisplayQueueFinish(void) { return 0; }

/* Deixa o jogo no maximo um quadro a frente da tela. */
void btv9_present(const void *base)
{
    btv9_flush(); push(C_PRESENT)->base = base; pushed(1); presents_in++;
    WAIT_UNTIL(presents_in - presents_out < 2);
}
static void screen_quad(const Tex *x, int w, int h)
{
    static GLuint prog; static const float quad[] = {-1, -1, 3, -1, -1, 3};
    if (!prog) {
        static const char *vs = "attribute vec2 p; varying vec2 t; void main(){ t = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5); gl_Position = vec4(p, 0.0, 1.0); }";
        static const char *fs = "precision mediump float; varying vec2 t; uniform sampler2D s; void main(){ gl_FragColor = texture2D(s, t); }";
        GLuint a = glCreateShader(GL_VERTEX_SHADER), b = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(a, 1, &vs, NULL); glCompileShader(a); glShaderSource(b, 1, &fs, NULL); glCompileShader(b);
        prog = glCreateProgram(); glAttachShader(prog, a); glAttachShader(prog, b); glBindAttribLocation(prog, 7, "p"); glLinkProgram(prog);
    }
    glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glColorMask(1, 1, 1, 1); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(prog); glActiveTexture(GL_TEXTURE0 + 6); glBindTexture(GL_TEXTURE_2D, x->gl);
    glUniform1i(glGetUniformLocation(prog, "s"), 6);
    GLint filter = x->gw == w && x->gh == h ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    tex[x - tex].sampler = ~0u; bound_rec[6] = 0;
    btv9_vbo_none(); glVertexAttribPointer(7, 2, GL_FLOAT, GL_FALSE, 0, quad); glEnableVertexAttribArray(7);
    glDrawArrays(GL_TRIANGLES, 0, 3); glDisableVertexAttribArray(7);
}
static void present_run(const void *base)
{
    Target *t = NULL; int w, h;
    btv9_vbo_none(); btv9_vbo_frame(); gl_forget();
    for (int i = 0; i < target_count; i++) if (targets[i].data == base) t = &targets[i];
    btv9_video_size(&w, &h);
    if (!(W.screen && W.target && W.target->data == base)) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, w, h);
        if (t) screen_quad(&tex[t->rec], w, h); else { glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); }
    }
    static int never = -1; if (never < 0) never = getenv("BTV9_SLOW") != NULL;
    frame_plan.last = !never && W.target && W.target->data == base && frame_plan.first == base && frame_plan.n > 1 ? frame_plan.n - 1 : -1;
    if (frame_plan.wrong) frame_plan.wrong--;
    W.screen = 0; frame_plan.n = 0; frame_plan.first = NULL;
    btv9_video_swap(); present_count++;
    static int debug = -1; if (debug < 0) debug = getenv("BTV9_DEBUG") != NULL;
    if (debug) { if (dumping) { dumping = 0; btv9_log("mostrado %p", base); } else if (!unlink("dump")) { dumping = 1; dump_n = 0; } }
    pthread_mutex_lock(&tex_lock);
    if (dead_count) { glDeleteTextures(dead_count, dead); dead_count = 0; }
    pthread_mutex_unlock(&tex_lock);
}

/* O quadro pronto em RGBA 960x544, linha 0 em cima (fotos do jogo e testes). */
int btv9_read_frame(const void *base, uint8_t *out, int *w, int *h)
{
    int result = -1; btv9_flush(); Cmd *q = push(C_READ);
    q->read.base = base; q->read.out = out; q->read.w = w; q->read.h = h; q->read.result = &result; pushed(1); btv9_sync();
    return result;
}
static int read_run(const Cmd *q)
{
    for (int i = 0; i < target_count; i++) if (targets[i].data == q->read.base) {
        const Tex *x = &tex[targets[i].rec]; *q->read.w = x->gw; *q->read.h = x->gh;
        if (q->read.out) { glBindFramebuffer(GL_FRAMEBUFFER, targets[i].fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, x->gw, x->gh, GL_RGBA, GL_UNSIGNED_BYTE, q->read.out); }
        return 0;
    }
    return -1;
}

/* ---- O que nao tem par no GL ---- */
int sceGxmCreateContext(const SceGxmContextParams *p, SceGxmContext **out) { memset(p->hostMem, 0, p->hostMemSize); *out = p->hostMem; return 0; }
int sceGxmDestroyContext(SceGxmContext *c) { (void)c; return 0; }
int sceGxmCreateRenderTarget(const SceGxmRenderTargetParams *p, SceGxmRenderTarget **out) { SceGxmRenderTargetParams *r = malloc(sizeof *r); *r = *p; *out = (void *)r; return 0; }
int sceGxmDestroyRenderTarget(SceGxmRenderTarget *r) { free(r); return 0; }
int sceGxmSyncObjectCreate(SceGxmSyncObject **o) { static int x; *o = (void *)&x; return 0; }
int sceGxmSyncObjectDestroy(SceGxmSyncObject *o) { (void)o; return 0; }
void sceGxmFinish(SceGxmContext *c) { (void)c; btv9_sync(); }
int sceGxmMapMemory(void *b, SceSize s, SceGxmMemoryAttribFlags a) { (void)b; (void)s; (void)a; return 0; }
int sceGxmUnmapMemory(void *b) { (void)b; return 0; }
int sceGxmMapVertexUsseMemory(void *b, SceSize s, unsigned int *o) { (void)b; (void)s; *o = 0; return 0; }
int sceGxmUnmapVertexUsseMemory(void *b) { (void)b; return 0; }
int sceGxmMapFragmentUsseMemory(void *b, SceSize s, unsigned int *o) { (void)b; (void)s; *o = 0; return 0; }
int sceGxmUnmapFragmentUsseMemory(void *b) { (void)b; return 0; }
volatile unsigned int *sceGxmGetNotificationRegion(void) { static volatile unsigned int r[512]; return r; }
int sceGxmNotificationWait(const SceGxmNotification *n) { while (*n->address != n->value) usleep(500); return 0; }
