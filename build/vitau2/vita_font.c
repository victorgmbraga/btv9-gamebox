/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fonte do sistema do Vita (vita2d_pgf) feita com a FreeType: um atlas, um desenho por letra (juntados em gxm_gl.c). */
#include "btv9.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdlib.h>
#include <vita2d.h>
#define PIXELS 20
#define ATLAS 512
#define GLYPHS 1024
typedef struct { uint32_t code; short x, y, w, h, left, top; float advance; } Glyph;
struct vita2d_pgf { FT_Face face; vita2d_texture *atlas; Glyph g[GLYPHS]; int count, x, y, row; };
static struct vita2d_pgf *shared;

vita2d_pgf *vita2d_load_default_pgf(void)
{
    static const char *const paths[] = {"font.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"};
    FT_Library lib; const char *own = getenv("BTV9_FONT");
    if (shared) return shared;
    if (FT_Init_FreeType(&lib)) return NULL;
    struct vita2d_pgf *f = calloc(1, sizeof *f); int ok = own && !FT_New_Face(lib, own, 0, &f->face);
    for (unsigned i = 0; !ok && i < sizeof paths / sizeof *paths; i++) ok = !FT_New_Face(lib, paths[i], 0, &f->face);
    if (!ok) { btv9_log("fonte: nenhuma encontrada"); free(f); return NULL; }
    FT_Set_Pixel_Sizes(f->face, 0, PIXELS);
    f->atlas = vita2d_create_empty_texture(ATLAS, ATLAS); f->x = f->y = 1;
    if (!f->atlas) { free(f); return NULL; }
    vita2d_texture_set_filters(f->atlas, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
    return shared = f;
}
void vita2d_free_pgf(vita2d_pgf *f) { (void)f; }

static uint32_t next_code(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s; uint32_t c = *p++; int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (n) c &= 0x3F >> n;
    while (n-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3F);
    *s = (const char *)p; return c;
}
static const Glyph *glyph(vita2d_pgf *f, uint32_t code)
{
    for (int i = 0; i < f->count; i++) if (f->g[i].code == code) return &f->g[i];
    if (f->count == GLYPHS || FT_Load_Char(f->face, code, FT_LOAD_RENDER)) return NULL;
    FT_GlyphSlot s = f->face->glyph; int w = s->bitmap.width, h = s->bitmap.rows;
    if (f->x + w + 1 > ATLAS) { f->x = 1; f->y += f->row + 1; f->row = 0; }
    if (f->y + h + 1 > ATLAS) return NULL;
    uint32_t *px = vita2d_texture_get_datap(f->atlas);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[(f->y + y) * ATLAS + f->x + x] = (uint32_t)s->bitmap.buffer[y * s->bitmap.pitch + x] << 24 | 0xFFFFFF;
    Glyph *g = &f->g[f->count++];
    *g = (Glyph){code, f->x, f->y, w, h, s->bitmap_left, s->bitmap_top, s->advance.x / 64.0f};
    f->x += w + 1; if (h > f->row) f->row = h;
    return g;
}
static int text(vita2d_pgf *f, float x, float y, unsigned color, float scale, const char *s, int draw, int *height)
{
    float at = x, widest = 0, line = PIXELS * 1.2f * scale; int lines = 1;
    if (!f || !s) return 0;
    while (*s) {
        uint32_t c = next_code(&s);
        if (c == '\n') { if (at - x > widest) widest = at - x; at = x; y += line; lines++; continue; }
        const Glyph *g = glyph(f, c); if (!g) continue;
        if (draw && g->w) vita2d_draw_texture_tint_part_scale(f->atlas, at + g->left * scale, y - g->top * scale, g->x, g->y, g->w, g->h, scale, scale, color);
        at += g->advance * scale;
    }
    if (at - x > widest) widest = at - x;
    if (height) *height = lines * line;
    return (int)(widest + 0.5f);
}
int vita2d_pgf_draw_text(vita2d_pgf *f, int x, int y, unsigned int color, float scale, const char *s) { return text(f, x, y, color, scale, s, 1, NULL); }
int vita2d_pgf_text_width(vita2d_pgf *f, float scale, const char *s) { return text(f, 0, 0, 0, scale, s, 0, NULL); }
int vita2d_pgf_text_height(vita2d_pgf *f, float scale, const char *s) { int h; text(f, 0, 0, 0, scale, s, 0, &h); return h; }
