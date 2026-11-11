// BTV9: força alfa 255 na tela antes de cada troca de quadro (SDL_GL_SwapWindow).
// O framebuffer do kmsdrm é ARGB e o OSD do Amlogic mistura alfa < 255 com a camada de baixo
// (imagem fantasma). Uso: LD_PRELOAD=/opt/btv9/btv9-opaque.so jogo
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef unsigned int GLenum; typedef unsigned char GLboolean; typedef int GLint; typedef float GLfloat;
typedef unsigned int GLbitfield;
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_SCISSOR_TEST 0x0C11
#define GL_COLOR_WRITEMASK 0x0C23
#define GL_COLOR_CLEAR_VALUE 0x0C22
#define GL_FRAMEBUFFER 0x8D40
#define GL_FRAMEBUFFER_BINDING 0x8CA6

static void (*real_swap)(void *);
static void *(*get_proc)(const char *);
static void (*pClear)(GLbitfield), (*pClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (*pColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
static void (*pGetIntegerv)(GLenum, GLint *), (*pGetFloatv)(GLenum, GLfloat *), (*pGetBooleanv)(GLenum, GLboolean *);
static GLboolean (*pIsEnabled)(GLenum);
static void (*pEnable)(GLenum), (*pDisable)(GLenum), (*pBindFramebuffer)(GLenum, unsigned int);

void SDL_GL_SwapWindow(void *window) {
    if (!real_swap) {
        real_swap = dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
        get_proc = dlsym(RTLD_DEFAULT, "SDL_GL_GetProcAddress");
    }
    if (!pClear && get_proc) {
        pClearColor = get_proc("glClearColor"); pColorMask = get_proc("glColorMask");
        pGetIntegerv = get_proc("glGetIntegerv"); pGetFloatv = get_proc("glGetFloatv");
        pGetBooleanv = get_proc("glGetBooleanv"); pIsEnabled = get_proc("glIsEnabled");
        pEnable = get_proc("glEnable"); pDisable = get_proc("glDisable");
        pBindFramebuffer = get_proc("glBindFramebuffer");
        pClear = get_proc("glClear");
    }
    if (pClear && pClearColor && pColorMask && pGetIntegerv && pGetFloatv && pGetBooleanv && pIsEnabled
        && pEnable && pDisable && pBindFramebuffer) {
        GLint fbo = 0; GLfloat cc[4]; GLboolean mask[4];
        pGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
        pGetFloatv(GL_COLOR_CLEAR_VALUE, cc);
        pGetBooleanv(GL_COLOR_WRITEMASK, mask);
        GLboolean scissor = pIsEnabled(GL_SCISSOR_TEST);
        if (fbo) pBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (scissor) pDisable(GL_SCISSOR_TEST);
        pColorMask(0, 0, 0, 1);
        pClearColor(0, 0, 0, 1);
        pClear(GL_COLOR_BUFFER_BIT);
        pColorMask(mask[0], mask[1], mask[2], mask[3]);
        pClearColor(cc[0], cc[1], cc[2], cc[3]);
        if (scissor) pEnable(GL_SCISSOR_TEST);
        if (fbo) pBindFramebuffer(GL_FRAMEBUFFER, fbo);
    }
    if (real_swap) real_swap(window);

    // BTV9_FPS=1 no ambiente: imprime os quadros por segundo a cada 5 s (stderr)
    static int fps_on = -1, frames = 0;
    static struct timespec t0;
    if (fps_on < 0) { fps_on = getenv("BTV9_FPS") != NULL; clock_gettime(CLOCK_MONOTONIC, &t0); }
    if (fps_on) {
        struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
        double dt = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
        frames++;
        if (dt >= 5.0) { fprintf(stderr, "BTV9_FPS %.1f\n", frames / dt); frames = 0; t0 = t; }
    }
}
