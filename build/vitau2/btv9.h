/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BTV9_H
#define BTV9_H
#include <psp2/types.h>
#include <psp2/gxm.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { unsigned calls, draws, vertices, scenes, reused, uploads, upload_bytes; double upload_ms; } BtvStats;
extern BtvStats btv9_stats;
void btv9_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
double btv9_ms(void);
void btv9_flush(void);
void btv9_memory_freed(const void *base, size_t size);
void btv9_texture_drop(const SceGxmTexture *texture);
void btv9_touch(const void *data);
void btv9_p8_palette(const void *palette);
void btv9_ubc_code(int code);
int btv9_ubc_chain(void *d, const uint8_t *s, uint32_t w, uint32_t h, uint32_t mips, uint32_t size, uint32_t block);
int btv9_p8_chain(void *d, const uint8_t *s, uint32_t w, uint32_t h, uint32_t mips, uint32_t size);
void btv9_present(const void *base);
int btv9_read_frame(const void *base, uint8_t *out, int *w, int *h);
int btv9_video_open(void);
void btv9_video_size(int *w, int *h);
void btv9_video_swap(void);
void btv9_gl_current(int on);
void btv9_worker_stop(void);
void btv9_sync(void);
extern double btv9_wait_ms;
void btv9_quit(void);
void btv9_vertex_heap(void *base, size_t size);
void btv9_vertex_heap_gone(const void *base);
void btv9_vbo_frame(void);
void btv9_vbo_none(void);
int btv9_vbo_same(const void *p, const void *q, size_t bytes);
long btv9_vbo_bind(const void *p, size_t bytes);
extern unsigned btv9_vbo_uploads, btv9_vbo_faults;
#endif
