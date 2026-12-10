// BTV9: elimina a imagem fantasma do OSD do Amlogic com custo zero por quadro.
// O SDL2 KMSDRM cria o framebuffer em ARGB8888 (AR24), e o OSD do Amlogic mistura pixels com
// alfa < 255 com a camada de baixo. Em vez de limpar o alfa na GPU a cada quadro, interceptamos
// o ioctl DRM_IOCTL_MODE_ADDFB2 / ADDFB (chamado só 2-3 vezes na criação do swapchain) e
// trocamos ARGB8888 -> XRGB8888 (XR24, como o RetroArch já usa): o canal alfa interno do EGL/GL
// continua disponível para os shaders, mas o OSD ignora o alfa no scanout para o HDMI.
// Uso: LD_PRELOAD=/opt/btv9/btv9-opaque.so jogo
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>

struct btv9_drm_fb_cmd {
    uint32_t fb_id;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bpp;
    uint32_t depth;
    uint32_t handle;
};

struct btv9_drm_fb_cmd2 {
    uint32_t fb_id;
    uint32_t width;
    uint32_t height;
    uint32_t pixel_format;
    uint32_t flags;
    uint32_t handles[4];
    uint32_t pitches[4];
    uint32_t offsets[4];
    uint64_t modifier[4];
};

_Static_assert(sizeof(struct btv9_drm_fb_cmd) == 28, "drm_mode_fb_cmd ABI mismatch");
_Static_assert(sizeof(struct btv9_drm_fb_cmd2) == 104, "drm_mode_fb_cmd2 ABI mismatch");

#define BTV9_DRM_IOCTL_MODE_ADDFB  _IOWR('d', 0xAE, struct btv9_drm_fb_cmd)
#define BTV9_DRM_IOCTL_MODE_ADDFB2 _IOWR('d', 0xB8, struct btv9_drm_fb_cmd2)

#define BTV9_FOURCC(a, b, c, d) \
    ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))

#define BTV9_FMT_ARGB8888 BTV9_FOURCC('A', 'R', '2', '4')
#define BTV9_FMT_XRGB8888 BTV9_FOURCC('X', 'R', '2', '4')
#define BTV9_FMT_ABGR8888 BTV9_FOURCC('A', 'B', '2', '4')
#define BTV9_FMT_XBGR8888 BTV9_FOURCC('X', 'B', '2', '4')

static int (*real_ioctl)(int, unsigned long, ...);
static void (*real_swap)(void *);

__attribute__((constructor))
static void btv9_opaque_init(void) {
    if (!real_ioctl)
        real_ioctl = dlsym(RTLD_NEXT, "ioctl");
}

int ioctl(int fd, unsigned long request, ...) {
    if (__builtin_expect(!real_ioctl, 0))
        real_ioctl = dlsym(RTLD_NEXT, "ioctl");

    va_list ap;
    va_start(ap, request);
    void *arg = va_arg(ap, void *);
    va_end(ap);

    if (__builtin_expect(request == BTV9_DRM_IOCTL_MODE_ADDFB2, 0) && arg) {
        struct btv9_drm_fb_cmd2 *orig = (struct btv9_drm_fb_cmd2 *)arg;
        uint32_t repl = 0;
        if (orig->pixel_format == BTV9_FMT_ARGB8888) repl = BTV9_FMT_XRGB8888;
        else if (orig->pixel_format == BTV9_FMT_ABGR8888) repl = BTV9_FMT_XBGR8888;
        if (repl) {
            struct btv9_drm_fb_cmd2 copy = *orig;
            copy.pixel_format = repl;
            int rc = real_ioctl(fd, request, &copy);
            if (rc == 0) {
                orig->fb_id = copy.fb_id;
                return 0;
            }
            // fallback transparente caso o driver recuse XR24 com algum modificador
        }
    } else if (__builtin_expect(request == BTV9_DRM_IOCTL_MODE_ADDFB, 0) && arg) {
        struct btv9_drm_fb_cmd *orig = (struct btv9_drm_fb_cmd *)arg;
        if (orig->depth == 32 && orig->bpp == 32) {
            struct btv9_drm_fb_cmd copy = *orig;
            copy.depth = 24;
            int rc = real_ioctl(fd, request, &copy);
            if (rc == 0) {
                orig->fb_id = copy.fb_id;
                return 0;
            }
        }
    }

    return real_ioctl(fd, request, arg);
}

void SDL_GL_SwapWindow(void *window) {
    if (__builtin_expect(!real_swap, 0))
        real_swap = dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    if (real_swap) real_swap(window);

    // BTV9_FPS=1 no ambiente: imprime os quadros por segundo a cada 5 s (stderr), sem custo em GL
    static int fps_on = -1, frames = 0;
    static struct timespec t0;
    if (__builtin_expect(fps_on < 0, 0)) {
        fps_on = getenv("BTV9_FPS") != NULL;
        clock_gettime(CLOCK_MONOTONIC, &t0);
    }
    if (__builtin_expect(fps_on, 0)) {
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        double dt = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
        frames++;
        if (dt >= 5.0) {
            fprintf(stderr, "BTV9_FPS %.1f\n", frames / dt);
            frames = 0;
            t0 = t;
        }
    }
}
