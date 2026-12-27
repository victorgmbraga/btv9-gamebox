/* SPDX-License-Identifier: GPL-3.0-or-later */
/* O resto do PS Vita que o VitaU2 usa, sobre SDL2 e Linux: memoria, tela, som, controle, teclado e sistema. */
#define _GNU_SOURCE
#include <math.h>
#include <sys/prctl.h>
#include "btv9.h"
#include <psp2/display.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengles2.h>
#include <SDL2/SDL_syswm.h>
#include <drm/drm.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

double btv9_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
void btv9_log(const char *format, ...)
{
    va_list a; va_start(a, format); fputs("[btv9] ", stderr); vfprintf(stderr, format, a); fputc('\n', stderr); va_end(a);
}

/* ---- Memoria: blocos numa faixa baixa, que cabe nos ponteiros de 32 bits do vita2d ---- */
#define BLOCKS 4096
static struct { void *base; size_t size; } blocks[BLOCKS];
static pthread_mutex_t block_lock = PTHREAD_MUTEX_INITIALIZER;
int sceKernelAllocMemBlock(const char *name, unsigned int type, SceSize size, void *opt)
{
    static uintptr_t next = 0x10000000u; int uid = -1; void *p = MAP_FAILED;
    (void)name; (void)type; (void)opt;
    size = (size + 4095u) & ~4095u;
    pthread_mutex_lock(&block_lock);
    for (int i = 1; i < BLOCKS && uid < 0; i++) if (!blocks[i].base) uid = i;
    for (int turn = 0; uid > 0 && turn < 4096 && p == MAP_FAILED; turn++) {
        if (next + size > 0xF0000000u) next = 0x10000000u;
        uintptr_t at = (next + 0xffffu) & ~(uintptr_t)0xffffu; /* alinhamento das texturas e superficies */
        p = mmap((void *)at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
        if (p != MAP_FAILED && (uintptr_t)p != at) { munmap(p, size); p = MAP_FAILED; }
        next = p == MAP_FAILED ? at + 0x1000000u : at + size;
    }
    if (p == MAP_FAILED) uid = 0x80024B0D; else { blocks[uid].base = p; blocks[uid].size = size; }
    pthread_mutex_unlock(&block_lock);
    return uid;
}
int sceKernelGetMemBlockBase(SceUID uid, void **base)
{
    if (uid <= 0 || uid >= BLOCKS || !blocks[uid].base) return -1;
    *base = blocks[uid].base; return 0;
}
int sceKernelFreeMemBlock(SceUID uid)
{
    if (uid <= 0 || uid >= BLOCKS || !blocks[uid].base) return -1;
    btv9_memory_freed(blocks[uid].base, blocks[uid].size); btv9_vertex_heap_gone(blocks[uid].base);
    pthread_mutex_lock(&block_lock);
    munmap(blocks[uid].base, blocks[uid].size); blocks[uid].base = NULL;
    pthread_mutex_unlock(&block_lock);
    return 0;
}
typedef struct { int size, user, cdram, phycont; } FreeMemory;
int sceKernelGetFreeMemorySize(FreeMemory *m) { m->user = 160 << 20; m->cdram = 100 << 20; m->phycont = 24 << 20; return 0; }
int sceAppMgrGetBudgetInfo(void *i) { (void)i; return -1; } /* nao e um app do sistema */
void *sceClibMemmove(void *to, const void *from, size_t n) { return memmove(to, from, n); }

/* A trava do heap do newlib (vita_heap_lock.c) nao existe na glibc. */
void nfsu2_heap_lock_main(void) {}
void nfsu2_heap_lock_helper(int k) { (void)k; }
void nfsu2_await_helpers(int w) { (void)w; }
void nfsu2_take_heap_waits(unsigned *o) { memset(o, 0, 4 * sizeof *o); }
int nfsu2_own_priority(void) { return 160; }
int nfsu2_heap_keep_room(void) { return 0; }
void *nfsu2_heap_last_room(size_t s, size_t a) { (void)s; (void)a; return NULL; }
unsigned nfsu2_heap_room_given(unsigned *b) { if (b) *b = 0; return 0; }
int nfsu2_heap_has(size_t p, int c) { (void)p; (void)c; return 1; }
unsigned nfsu2_heap_largest(void) { return 64u << 20; }

/* ---- Linhas e tempo ---- */
SceUInt64 sceKernelGetProcessTimeWide(void) { return (SceUInt64)(btv9_ms() * 1e3); }
int sceKernelGetThreadId(void) { return (int)syscall(SYS_gettid); }
int sceKernelChangeThreadPriority(SceUID t, int p) { (void)t; (void)p; return 0; }
int sceKernelGetThreadCurrentPriority(void) { return 160; }
int sceKernelGetThreadCpuAffinityMask(SceUID t) { (void)t; return 0; }
int sceKernelChangeThreadCpuAffinityMask(SceUID t, int m) { (void)t; (void)m; return 0; }
int sceKernelGetThreadInfo(SceUID t, void *i) { (void)t; (void)i; return -1; }
int sceKernelDelayThread(unsigned us) { usleep(us); return 0; }
int sceKernelDelayThreadCB(unsigned us) { usleep(us); return 0; }
static sem_t sems[16]; static int sem_count;
int sceKernelCreateSema(const char *n, unsigned a, int init, int max, void *o) { (void)n; (void)a; (void)max; (void)o; if (sem_count == 16) return -1; sem_init(&sems[sem_count], 0, init); return ++sem_count; }
int sceKernelWaitSema(SceUID s, int n, unsigned *t) { (void)t; while (n--) while (sem_wait(&sems[s - 1]) && errno == EINTR); return 0; }
int sceKernelSignalSema(SceUID s, int n) { while (n--) sem_post(&sems[s - 1]); return 0; }
int sceKernelCreateCallback(const char *n, unsigned a, void *f, void *u) { (void)n; (void)a; (void)f; (void)u; return 1; }
int sceKernelPowerTick(int t) { (void)t; return 0; }
int sceKernelGetRandomNumber(void *o, SceSize n) { return getrandom(o, n, 0) == (ssize_t)n ? 0 : -1; }
/* As pilhas do Vita foram medidas em 32 bits; aqui os quadros sao maiores. */
int __real_pthread_attr_setstacksize(pthread_attr_t *a, size_t s);
int __wrap_pthread_attr_setstacksize(pthread_attr_t *a, size_t s) { return __real_pthread_attr_setstacksize(a, s * 2 + 512 * 1024); }

/* ---- Tela ---- */
static SDL_Window *window; static SDL_GLContext gl; static int screen_w = 1280, screen_h = 720;
void btv9_gl_current(int on) { if (SDL_GL_MakeCurrent(window, on ? gl : NULL)) btv9_log("contexto: %s", SDL_GetError()); }
int btv9_video_open(void)
{
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) { btv9_log("SDL: %s", SDL_GetError()); return -1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    window = SDL_CreateWindow("NFSU2", 0, 0, screen_w, screen_h, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!window || !(gl = SDL_GL_CreateContext(window))) { btv9_log("janela: %s", SDL_GetError()); return -1; }
    SDL_GL_SetSwapInterval(getenv("BTV9_NOVSYNC") ? 0 : 1); SDL_ShowCursor(SDL_DISABLE);
    SDL_GL_GetDrawableSize(window, &screen_w, &screen_h);
    return 0;
}
void btv9_video_size(int *w, int *h) { *w = screen_w; *h = screen_h; }
void btv9_quit(void) { btv9_worker_stop(); if (gl) SDL_GL_DeleteContext(gl); if (window) SDL_DestroyWindow(window); gl = NULL; window = NULL; SDL_Quit(); }
static void pads_update(void);
/* BTV9_LOCK=30: uma troca a cada N atualizacoes da TV (60 / LOCK), contadas pela placa, para o ritmo ficar parelho. */
static int lock_every = -1, drm_fd = -1; static uint32_t lock_last; static unsigned lock_late;
static volatile int lock_on; void btv9_lock(int on) { lock_on = on; } /* o jogo liga no mundo e desliga nos menus */
static int vblank(int absolute, uint32_t *count)
{
    union drm_wait_vblank v = {.request = {.type = absolute ? _DRM_VBLANK_ABSOLUTE : _DRM_VBLANK_RELATIVE, .sequence = absolute ? *count : 0}};
    int r; do { r = ioctl(drm_fd, DRM_IOCTL_WAIT_VBLANK, &v); if (absolute) v.request.type = _DRM_VBLANK_ABSOLUTE; } while (r < 0 && errno == EINTR);
    if (!r) *count = v.reply.sequence;
    return r;
}
static void lock_open(void)
{
    const char *e = getenv("BTV9_LOCK"); int fps = e ? atoi(e) : 0; lock_every = fps > 0 && fps < 60 ? (60 + fps / 2) / fps : 0;
    if (!lock_every) return;
    SDL_SysWMinfo i; SDL_VERSION(&i.version);
    if (SDL_GetWindowWMInfo(window, &i) && i.subsystem == SDL_SYSWM_KMSDRM) drm_fd = i.info.kmsdrm.drm_fd;
    if (drm_fd < 0 || vblank(0, &lock_last)) { btv9_log("trava de fps: sem contador da tela (%s)", strerror(errno)); lock_every = 0; return; }
    btv9_log("trava de fps: uma troca a cada %d atualizacoes", lock_every);
}
static void lock_wait(void) { glFlush(); uint32_t want = lock_last + lock_every; vblank(1, &want); }
static void lock_done(void)
{
    uint32_t now; if (vblank(0, &now)) return;
    if (now - lock_last > (uint32_t)lock_every) lock_late++;
    lock_last = now;
}
void btv9_video_swap(void)
{
    if (lock_every < 0) lock_open();
    static int was; int on = lock_every && lock_on;
    if (on && !was) vblank(0, &lock_last);
    was = on; if (on) lock_wait();
    static double since; static int frames, stats = -1; double t0 = btv9_ms(); static double wait;
    SDL_GL_SwapWindow(window); wait += btv9_ms() - t0; frames++;
    if (on) lock_done();
    if (stats < 0) stats = getenv("BTV9_STATS") != NULL;
    if (!since) since = t0;
    if (stats && t0 - since > 2000) {
        double f = frames;
        btv9_log("fps %.1f | troca %.1f ms | desenhos %.0f de %.0f (%.0f rapidos) | vertices %.0f | cenas %.1f | texturas %u, %.1f MB, %.0f ms | vbo %u envios %u escritas | jogo esperou %.1f ms | atrasados %u",
                 f * 1000 / (t0 - since), wait / f, btv9_stats.draws / f, btv9_stats.calls / f, btv9_stats.reused / f, btv9_stats.vertices / f, btv9_stats.scenes / f,
                 btv9_stats.uploads, btv9_stats.upload_bytes / 1048576.0, btv9_stats.upload_ms, btv9_vbo_uploads, btv9_vbo_faults, btv9_wait_ms / f, lock_late); lock_late = 0; btv9_wait_ms = 0; btv9_vbo_uploads = btv9_vbo_faults = 0;
        memset(&btv9_stats, 0, sizeof btv9_stats); since = t0; frames = 0; wait = 0;
    }
}
int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *f, SceDisplaySetBufSync sync) { (void)sync; btv9_present(f->base); pads_update(); return 0; }
int sceDisplayWaitVblankStart(void) { return 0; }
int sceSysmoduleLoadModule(int id) { (void)id; return 0; }
int sceSysmoduleUnloadModule(int id) { (void)id; return 0; }
int sceSysmoduleIsLoaded(int id) { (void)id; return 0; }
int sceSharedFbOpen(int i) { (void)i; return -1; }
int sceSharedFbClose(int i) { (void)i; return -1; }
int sceSharedFbBegin(int i, void *p) { (void)i; (void)p; return -1; }
int sceSharedFbEnd(int i) { (void)i; return -1; }
int sceSharedFbGetInfo(int i, void *p) { (void)i; (void)p; return -1; }

/* ---- Controle: um DualShock 4 na porta 1 ---- */
static SDL_GameController *pad; static SDL_JoystickID pad_id = -1;
static struct { uint32_t buttons; uint8_t lx, ly, rx, ry, lt, rt; } now_pad = {0, 128, 128, 128, 128, 0, 0};
static pthread_mutex_t pad_lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t pressed; /* botoes apertados desde a ultima leitura do teclado da tela */
static uint8_t stick(SDL_GameControllerAxis a) { return (uint8_t)((SDL_GameControllerGetAxis(pad, a) + 32768) >> 8); }
static uint8_t trigger(SDL_GameControllerAxis a) { return (uint8_t)(SDL_GameControllerGetAxis(pad, a) >> 7); }
static void pads_update(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_CONTROLLERDEVICEADDED && !pad && (pad = SDL_GameControllerOpen(e.cdevice.which))) {
            pad_id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)); btv9_log("controle: %s", SDL_GameControllerName(pad));
        } else if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad && e.cdevice.which == pad_id) {
            SDL_GameControllerClose(pad); pad = NULL;
            for (int i = 0; !pad && i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) pad_id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
        } else if (e.type == SDL_QUIT) { btv9_quit(); _exit(0); }
    }
    static const struct { SDL_GameControllerButton b; uint32_t bit; } map[] = {
        {SDL_CONTROLLER_BUTTON_BACK, 0x1}, {SDL_CONTROLLER_BUTTON_LEFTSTICK, 0x2}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, 0x4}, {SDL_CONTROLLER_BUTTON_START, 0x8},
        {SDL_CONTROLLER_BUTTON_DPAD_UP, 0x10}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0x20}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0x40}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0x80},
        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0x400}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0x800},
        {SDL_CONTROLLER_BUTTON_Y, 0x1000}, {SDL_CONTROLLER_BUTTON_B, 0x2000}, {SDL_CONTROLLER_BUTTON_A, 0x4000}, {SDL_CONTROLLER_BUTTON_X, 0x8000}};
    uint32_t b = 0;
    pthread_mutex_lock(&pad_lock);
    if (pad) {
        for (unsigned i = 0; i < sizeof map / sizeof *map; i++) if (SDL_GameControllerGetButton(pad, map[i].b)) b |= map[i].bit;
        now_pad.lx = stick(SDL_CONTROLLER_AXIS_LEFTX); now_pad.ly = stick(SDL_CONTROLLER_AXIS_LEFTY);
        now_pad.rx = stick(SDL_CONTROLLER_AXIS_RIGHTX); now_pad.ry = stick(SDL_CONTROLLER_AXIS_RIGHTY);
        now_pad.lt = trigger(SDL_CONTROLLER_AXIS_TRIGGERLEFT); now_pad.rt = trigger(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        if (now_pad.lt > 60) b |= 0x100;
        if (now_pad.rt > 60) b |= 0x200;
    } else { now_pad.lx = now_pad.ly = now_pad.rx = now_pad.ry = 128; now_pad.lt = now_pad.rt = 0; }
    pressed |= b & ~now_pad.buttons; now_pad.buttons = b;
    pthread_mutex_unlock(&pad_lock);
}
typedef struct { uint64_t time; uint32_t buttons; uint8_t lx, ly, rx, ry; uint8_t reserved[16]; } PadData;
static int ime_open;
static int read_pad(PadData *d, int paired)
{
    memset(d, 0, sizeof *d); d->time = sceKernelGetProcessTimeWide();
    pthread_mutex_lock(&pad_lock);
    d->buttons = now_pad.buttons; d->lx = now_pad.lx; d->ly = now_pad.ly; d->rx = now_pad.rx; d->ry = now_pad.ry;
    d->reserved[4] = now_pad.lt; d->reserved[5] = now_pad.rt;
    pthread_mutex_unlock(&pad_lock);
    if (ime_open) { d->buttons = 0; d->lx = d->ly = d->rx = d->ry = 128; d->reserved[4] = d->reserved[5] = 0; }
    if (!paired) d->buttons &= 0xF0F9;
    return 1;
}
int sceCtrlSetSamplingMode(int m) { (void)m; return 0; }
int sceCtrlSetSamplingModeExt(int m) { (void)m; return 0; }
int sceCtrlPeekBufferPositive(int p, PadData *d, int n) { (void)p; (void)n; return read_pad(d, 0); }
int sceCtrlPeekBufferPositive2(int p, PadData *d, int n) { (void)p; (void)n; return read_pad(d, 1); }
int sceCtrlGetControllerPortInfo(uint8_t *i) { memset(i, 0, 16); i[0] = 2; i[1] = pad ? 8 : 0; return 0; }
int sceCtrlIsMultiControllerSupported(void) { return 1; }
int sceCtrlSetActuator(int p, const uint8_t *s) { (void)p; return pad ? SDL_GameControllerRumble(pad, s[1] * 257, s[0] * 257, 1000) : -1; }
int sceTouchSetSamplingState(unsigned p, unsigned s) { (void)p; (void)s; return 0; }
int sceTouchPeek(unsigned p, void *d, unsigned n) { (void)p; (void)n; memset(d, 0, 0x90); return 1; }
int sceTouchGetPanelInfo(unsigned p, void *i) { (void)p; (void)i; return -1; }

/* ---- Som: as portas do Vita somadas numa saida so ---- */
#define PORTS 8
#define QUEUE 16384u /* quadros por porta, potencia de 2 */
typedef struct { int open, len, stereo; double rate, frac; int vol[2]; int16_t (*q)[2]; uint32_t in, out; } Port;
static Port ports[PORTS]; static SDL_AudioDeviceID audio; static int audio_rate = 48000;
static pthread_mutex_t audio_lock = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t audio_more = PTHREAD_COND_INITIALIZER;
static void mix(void *u, uint8_t *out, int bytes)
{
    int16_t *o = (int16_t *)out; int n = bytes / 4; static float acc[8192][2]; (void)u;
    if (n > 8192) n = 8192;
    memset(acc, 0, n * sizeof *acc);
    pthread_mutex_lock(&audio_lock);
    for (int p = 0; p < PORTS; p++) {
        Port *k = &ports[p]; if (!k->open) continue;
        double step = k->rate / audio_rate; float vl = k->vol[0] / 32768.0f, vr = k->vol[1] / 32768.0f;
        for (int i = 0; i < n && k->in != k->out; i++) {
            const int16_t *a = k->q[k->out % QUEUE], *b = k->in - k->out > 1 ? k->q[(k->out + 1) % QUEUE] : a; float f = k->frac;
            acc[i][0] += (a[0] + (b[0] - a[0]) * f) * vl; acc[i][1] += (a[1] + (b[1] - a[1]) * f) * vr;
            for (k->frac += step; k->frac >= 1 && k->in != k->out; k->frac -= 1) k->out++;
        }
    }
    pthread_cond_broadcast(&audio_more); pthread_mutex_unlock(&audio_lock);
    static int btv9_stats = -1; if (btv9_stats < 0) btv9_stats = getenv("BTV9_STATS") != NULL;
    if (btv9_stats) { /* pico e faltas de som, a cada ~4 s */
        static float peak; static int left, dry; float m = 0;
        for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) m = fmaxf(m, fabsf(acc[i][c]));
        peak = fmaxf(peak, m); dry += m == 0; left += n;
        if (left > 4 * audio_rate) { btv9_log("som: pico %.0f%% | blocos mudos %d de %d", peak / 327.67f, dry, left / n); peak = 0; left = dry = 0; }
    }
    for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) { float v = acc[i][c]; o[2 * i + c] = v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
}
int sceAudioOutOpenPort(int type, int len, int freq, int mode)
{
    int id = -1; (void)type;
    pthread_mutex_lock(&audio_lock);
    if (!audio) {
        SDL_AudioSpec want = {.freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024, .callback = mix}, got;
        SDL_InitSubSystem(SDL_INIT_AUDIO);
        audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
        if (!audio) { btv9_log("som: %s", SDL_GetError()); audio = ~0u; } else { audio_rate = got.freq; SDL_PauseAudioDevice(audio, 0); }
    }
    for (int i = 0; i < PORTS && id < 0; i++) if (!ports[i].open) id = i;
    if (id >= 0) {
        int16_t(*q)[2] = ports[id].q ? ports[id].q : malloc(QUEUE * sizeof *q);
        ports[id] = (Port){.open = 1, .len = len, .stereo = mode == 1, .rate = freq, .vol = {32768, 32768}, .q = q};
    }
    pthread_mutex_unlock(&audio_lock);
    return id < 0 ? id : id + 1;
}
int sceAudioOutSetVolume(int port, int flag, int *vol)
{
    if (port < 1 || port > PORTS) return -1;
    if (flag & 1) ports[port - 1].vol[0] = vol[0];
    if (flag & 2) ports[port - 1].vol[1] = vol[1];
    return 0;
}
/* Como no Vita: volta quando o bloco anterior comecou a tocar, com um ainda na fila. */
int sceAudioOutOutput(int port, const void *buf)
{
    if (port < 1 || port > PORTS || !ports[port - 1].open) return -1;
    Port *k = &ports[port - 1]; const int16_t *s = buf;
    if (audio == ~0u) { usleep((useconds_t)(k->len * 1e6 / k->rate)); return 0; }
    pthread_mutex_lock(&audio_lock);
    while (k->in - k->out > (buf ? (uint32_t)k->len : 0)) pthread_cond_wait(&audio_more, &audio_lock);
    if (s) for (int i = 0; i < k->len; i++, k->in++) { int16_t *d = k->q[k->in % QUEUE]; d[0] = k->stereo ? s[2 * i] : s[i]; d[1] = k->stereo ? s[2 * i + 1] : s[i]; }
    pthread_mutex_unlock(&audio_lock);
    return k->len;
}
int sceAudioOutGetRestSample(int port) { if (port < 1 || port > PORTS) return -1; const Port *k = &ports[port - 1]; uint32_t n = k->in - k->out; return n > (uint32_t)k->len ? k->len : (int)n; }
int sceAudioOutReleasePort(int port) { if (port < 1 || port > PORTS) return -1; pthread_mutex_lock(&audio_lock); ports[port - 1].open = 0; pthread_mutex_unlock(&audio_lock); return 0; }
/* Sem o decodificador do Vita: o jogo tem o proprio, em software. */
int sceAudiodecInitLibrary(unsigned t, void *i) { (void)t; (void)i; return -1; }
int sceAudiodecCreateDecoder(void *c, unsigned t) { (void)c; (void)t; return -1; }
int sceAudiodecDeleteDecoder(void *c) { (void)c; return 0; }
int sceAudiodecDecode(void *c) { (void)c; return -1; }
int sceAudiodecClearContext(void *c) { (void)c; return -1; }
int nfsu2_avc_open(unsigned w, unsigned h, unsigned r, unsigned *m) { (void)w; (void)h; (void)r; if (m) *m = 0; return -1; }
int nfsu2_avc_decode(const void *u, unsigned s, void *y, void *c, unsigned p) { (void)u; (void)s; (void)y; (void)c; (void)p; return -1; }
void nfsu2_avc_close(void) {}

/* ---- Teclado do sistema, desenhado aqui e usado pelo controle ---- */
typedef struct {
    uint32_t sdk, method; uint64_t languages; int32_t forced; uint32_t type, option; void *filter; uint32_t dialog, textbox;
    const uint16_t *title; uint32_t max; uint16_t *initial, *text; /* o resto nao interessa */
} ImeParam;
typedef struct { int result, button; char reserved[28]; } ImeResult;
static const ImeParam *ime; static int ime_status, ime_button, ime_row, ime_col, ime_len, ime_upper = 1;
static const char *const ime_rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.: "};
extern void vita2d_draw_rectangle(float, float, float, float, unsigned); extern void *vita2d_load_default_pgf(void);
extern int vita2d_pgf_draw_text(void *, int, int, unsigned, float, const char *); extern int vita2d_pgf_text_width(void *, float, const char *);
int sceImeDialogInit(const ImeParam *p)
{
    ime = p; ime_status = 1; ime_open = 1; ime_row = 1; ime_col = 0; ime_len = 0; ime_upper = 1;
    while (p->initial && p->initial[ime_len] && ime_len < (int)p->max) { p->text[ime_len] = p->initial[ime_len]; ime_len++; }
    p->text[ime_len] = 0; pthread_mutex_lock(&pad_lock); pressed = 0; pthread_mutex_unlock(&pad_lock);
    return 0;
}
int sceImeDialogGetStatus(void) { return ime_status; }
int sceImeDialogGetResult(ImeResult *r) { memset(r, 0, sizeof *r); r->button = ime_button; return 0; }
int sceImeDialogTerm(void) { ime_status = 0; ime_open = 0; ime = NULL; return 0; }
/* Chamado pelo jogo no fim do quadro: aqui so se le o controle; o desenho e em btv9_ime_draw. */
int vita2d_common_dialog_update(void)
{
    if (!ime_open || ime_status != 1) return 0;
    pthread_mutex_lock(&pad_lock); uint32_t b = pressed; pressed = 0; pthread_mutex_unlock(&pad_lock);
    if (b & 0x10) ime_row = (ime_row + 3) % 4;
    if (b & 0x40) ime_row = (ime_row + 1) % 4;
    if (b & 0x80) ime_col = (ime_col + 9) % 10;
    if (b & 0x20) ime_col = (ime_col + 1) % 10;
    if (b & 0x1000) ime_upper = !ime_upper;
    if (b & 0x4000 && ime_len < (int)ime->max) {
        char c = ime_rows[ime_row][ime_col]; if (!ime_upper && c >= 'A' && c <= 'Z') c += 32;
        ime->text[ime_len++] = c; ime->text[ime_len] = 0;
    }
    if (b & 0x8000 && ime_len) ime->text[--ime_len] = 0;
    if (b & 0x2008) { ime_button = b & 8 ? 2 : 1; ime_status = 2; } /* START confirma, B cancela */
    return 0;
}
void btv9_ime_draw(void)
{
    static void *font; char line[256]; int n = 0;
    if (!ime_open || ime_status != 1) return;
    if (!font) font = vita2d_load_default_pgf();
    vita2d_draw_rectangle(180, 90, 600, 364, 0xF0201810u);
    for (const uint16_t *t = ime->title; t && *t && n < 255; t++) line[n++] = *t < 128 ? *t : '?';
    line[n] = 0; vita2d_pgf_draw_text(font, 210, 130, 0xFFFFFFFFu, 1.0f, line);
    for (n = 0; n < ime_len && n < 200; n++) line[n] = ime->text[n] < 128 ? ime->text[n] : '?';
    line[n++] = '_'; line[n] = 0;
    vita2d_draw_rectangle(210, 145, 540, 40, 0xFF403020u); vita2d_pgf_draw_text(font, 220, 173, 0xFF80E0FFu, 1.0f, line);
    for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) {
        int x = 210 + c * 54, y = 200 + r * 48, on = r == ime_row && c == ime_col; char k[2] = {ime_rows[r][c], 0};
        if (!ime_upper && k[0] >= 'A' && k[0] <= 'Z') k[0] += 32;
        vita2d_draw_rectangle(x, y, 50, 44, on ? 0xFF2080F0u : 0xFF504030u);
        vita2d_pgf_draw_text(font, x + 18, y + 30, 0xFFFFFFFFu, 1.0f, k[0] == ' ' ? "_" : k);
    }
    vita2d_pgf_draw_text(font, 210, 430, 0xFFC0C0C0u, 0.8f, "A escreve   X apaga   Y maiuscula   START confirma   B cancela");
}

/* ---- Sistema ---- */
int sceKernelExitProcess(int s) { btv9_quit(); _exit(s); }
/* Voltar ao menu principal e comecar o programa de novo, como no Vita. */
/* nome fixo do processo: ao se reabrir por /proc/self/exe ele viraria "exe" e o btv9-hold-exit nao o fecharia */
__attribute__((constructor)) static void btv9_name(void) { prctl(PR_SET_NAME, "nfsu2-vita"); }
int sceAppMgrLoadExec(const char *p, char *const a[], const void *o)
{
    (void)p; (void)a; (void)o; char *argv[] = {"nfsu2", NULL}; btv9_quit(); execv("/proc/self/exe", argv); _exit(1);
}
int sceAppUtilInit(void *i, void *b) { (void)i; (void)b; return 0; }
int sceAppUtilSystemParamGetInt(unsigned id, int *v) { (void)id; *v = 1; return 0; } /* ingles dos EUA */
int scePowerGetArmClockFrequency(void) { return 444; } int scePowerGetBusClockFrequency(void) { return 222; }
int scePowerGetGpuClockFrequency(void) { return 222; } int scePowerGetGpuXbarClockFrequency(void) { return 166; }
int scePowerSetArmClockFrequency(int f) { (void)f; return 0; } int scePowerSetBusClockFrequency(int f) { (void)f; return 0; }
int scePowerSetGpuClockFrequency(int f) { (void)f; return 0; } int scePowerSetGpuXbarClockFrequency(int f) { (void)f; return 0; }
int scePowerRegisterCallback(int c) { (void)c; return 0; } int scePowerIsPowerOnline(void) { return 1; }
int scePowerIsBatteryCharging(void) { return 0; } int scePowerGetBatteryLifePercent(void) { return 100; }
int scePowerGetBatteryLifeTime(void) { return 600; } int scePowerGetBatteryRemainCapacity(void) { return 100; }
int scePowerGetBatteryVolt(void) { return 4000; } int scePowerGetBatteryTemp(void) { return 3000; }
/* Sem jogo em rede por enquanto. */
int sceNetInit(void *p) { (void)p; return -1; } int sceNetCtlInit(void) { return -1; }
int sceNetCtlInetGetState(int *s) { *s = 0; return -1; } int sceNetCtlInetGetInfo(int c, void *i) { (void)c; (void)i; return -1; }
/* As chamadas de cartao do Vita: o std do Rust usa as do Linux. */
int sceIoOpen(const char *f, int a, int m) { (void)f; (void)a; (void)m; return -1; } int sceIoClose(int f) { (void)f; return -1; }
int sceIoRead(int f, void *b, unsigned n) { (void)f; (void)b; (void)n; return -1; } int sceIoWrite(int f, const void *b, unsigned n) { (void)f; (void)b; (void)n; return -1; }
long long sceIoLseek(int f, long long o, int w) { (void)f; (void)o; (void)w; return -1; } long sceIoLseek32(int f, long o, int w) { (void)f; (void)o; (void)w; return -1; }
int sceIoPread(int f, void *b, unsigned n, long long o) { (void)f; (void)b; (void)n; (void)o; return -1; } int sceIoPwrite(int f, const void *b, unsigned n, long long o) { (void)f; (void)b; (void)n; (void)o; return -1; }
int sceIoGetstatByFd(int f, void *s) { (void)f; (void)s; return -1; } int sceIoChstatByFd(int f, const void *s, unsigned b) { (void)f; (void)s; (void)b; return -1; } int sceIoSyncByFd(int f, int g) { (void)f; (void)g; return -1; }
/* A trava leve do Vita tem 32 bytes; a do Linux fica fora dela. */
typedef struct { pthread_mutex_t *m; uint64_t rest[3]; } LwWork;
int sceKernelCreateLwMutex(LwWork *w, const char *n, unsigned a, int c, const void *o)
{
    pthread_mutexattr_t r; (void)n; (void)a; (void)o; pthread_mutexattr_init(&r); pthread_mutexattr_settype(&r, PTHREAD_MUTEX_RECURSIVE);
    w->m = malloc(sizeof *w->m); pthread_mutex_init(w->m, &r); while (c-- > 0) pthread_mutex_lock(w->m); return 0;
}
int sceKernelLockLwMutex(LwWork *w, int n, unsigned *t) { (void)t; while (n--) pthread_mutex_lock(w->m); return 0; }
int sceKernelTryLockLwMutex(LwWork *w, int n) { (void)n; return pthread_mutex_trylock(w->m) ? -1 : 0; }
int sceKernelUnlockLwMutex(LwWork *w, int n) { while (n--) pthread_mutex_unlock(w->m); return 0; }
int sceKernelDeleteLwMutex(LwWork *w) { pthread_mutex_destroy(w->m); free(w->m); w->m = NULL; return 0; }
int _sceSharedFbOpen(int i, unsigned v) { (void)i; (void)v; return -1; }
