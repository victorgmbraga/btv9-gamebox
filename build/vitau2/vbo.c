/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Vertices que ficam parados (cidade, carros) guardados na placa, em vez de copiados a cada desenho.
 * O jogo escreve direto na memoria "do Vita"; para saber quando muda, cada bloco de 64 KB ja enviado fica so para leitura:
 * a primeira escrita gera SIGSEGV, que libera o bloco e o marca para novo envio. Blocos reescritos o tempo todo (a luz dos
 * carros) saem do esquema e seguem copiados. */
#define _GNU_SOURCE
#include "btv9.h"
#include <GLES2/gl2.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#define UNIT 65536u
#define PER 8u                 /* blocos por buffer do GL */
#define CHUNK (UNIT * PER)
enum { DIRTY, CLEAN, HOT };
typedef struct { _Atomic uint8_t state; uint8_t faults; _Atomic uint32_t when; uint32_t window; } Unit;
static uint8_t *heap; static size_t heap_size; static Unit *units; static GLuint *chunks;
static _Atomic uint32_t frame = 100; static struct sigaction before; static GLuint bound; static int off = -1;
unsigned btv9_vbo_uploads, btv9_vbo_faults;

static void on_write(int sig, siginfo_t *i, void *c)
{
    uintptr_t at = (uintptr_t)i->si_addr;
    if (heap && at >= (uintptr_t)heap && at < (uintptr_t)heap + heap_size) {
        size_t n = (at - (uintptr_t)heap) / UNIT;
        units[n].when = frame; units[n].state = DIRTY; btv9_vbo_faults++;
        mprotect(heap + n * UNIT, UNIT, PROT_READ | PROT_WRITE);
        return;
    }
    if (before.sa_flags & SA_SIGINFO && before.sa_sigaction) before.sa_sigaction(sig, i, c);
    else if (before.sa_handler != SIG_DFL && before.sa_handler != SIG_IGN) before.sa_handler(sig);
    else { signal(SIGSEGV, SIG_DFL); }
}
void btv9_vertex_heap(void *base, size_t size)
{
    if (off < 0) off = getenv("BTV9_NOVBO") != NULL;
    if (off || heap || size < 8u << 20) return;
    units = calloc(size / UNIT + 1, sizeof *units); chunks = calloc(size / CHUNK + 1, sizeof *chunks);
    struct sigaction a = {.sa_sigaction = on_write, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER};
    heap_size = size / CHUNK * CHUNK; heap = base; sigaction(SIGSEGV, &a, &before);
    btv9_log("vertices: %zu MB acompanhados em %p", size >> 20, base);
}
void btv9_vertex_heap_gone(const void *base) { if (base == heap) heap = NULL; }
void btv9_vbo_frame(void) { frame++; bound = 0; }
void btv9_vbo_none(void) { if (bound) { glBindBuffer(GL_ARRAY_BUFFER, 0); bound = 0; } }

static void upload(size_t c)
{
    uint32_t now = frame;
    for (size_t n = c * PER; n < c * PER + PER; n++) {
        Unit *u = &units[n];
        if (u->state != DIRTY || now - u->when < 3) continue;
        if (now - u->window > 240) { u->window = now; u->faults = 0; }
        if (++u->faults > 8) { u->state = HOT; continue; }   /* reescrito sempre: nao vale a pena */
        u->state = CLEAN; mprotect(heap + n * UNIT, UNIT, PROT_READ);
    }
    if (!chunks[c]) glGenBuffers(1, &chunks[c]);
    glBindBuffer(GL_ARRAY_BUFFER, chunks[c]); bound = chunks[c];
    glBufferData(GL_ARRAY_BUFFER, CHUNK, heap + c * CHUNK, GL_STATIC_DRAW); btv9_vbo_uploads++;
}
/* Liga o buffer que contem [p, p+bytes) e da o deslocamento nele; -1: usar a memoria do jogo. */
long btv9_vbo_bind(const void *p, size_t bytes)
{
    size_t at = (const uint8_t *)p - heap;
    if (!heap || (const uint8_t *)p < heap || at + bytes > heap_size || at / CHUNK != (at + bytes - 1) / CHUNK) { btv9_vbo_none(); return -1; }
    size_t c = at / CHUNK; int again = 0;
    for (size_t n = at / UNIT; n <= (at + bytes - 1) / UNIT; n++) {
        if (units[n].state == HOT || (units[n].state == DIRTY && frame - units[n].when < 3)) { btv9_vbo_none(); return -1; }
        again |= units[n].state == DIRTY;
    }
    if (again) {
        upload(c);
        for (size_t n = at / UNIT; n <= (at + bytes - 1) / UNIT; n++) if (units[n].state != CLEAN) { btv9_vbo_none(); return -1; }
    }
    if (bound != chunks[c]) { glBindBuffer(GL_ARRAY_BUFFER, chunks[c]); bound = chunks[c]; }
    return at % CHUNK;
}
/* q ainda esta no mesmo buffer que p, com tudo ja enviado? */
int btv9_vbo_same(const void *p, const void *q, size_t bytes)
{
    size_t a = (const uint8_t *)p - heap, b = (const uint8_t *)q - heap;
    if (!heap || (const uint8_t *)p < heap || (const uint8_t *)q < heap || b + bytes > heap_size || a / CHUNK != b / CHUNK || b / CHUNK != (b + bytes - 1) / CHUNK) return 0;
    for (size_t n = b / UNIT; n <= (b + bytes - 1) / UNIT; n++) if (units[n].state != CLEAN) return 0;
    return units[a / UNIT].state == CLEAN;
}
