// BTV9: controle remoto 2.4 GHz (Beken BK2451 -> IR NEC no meson-ir) -> teclado virtual (uinput).
// Lê pulsos brutos de /dev/lirc0, filtra ruído de linha, decodifica NEC e injeta teclas
// no uinput "nec-2g4-remote". Substitui a versão Python+evdev (~15 MB RAM -> ~1 MB, zero polling).
// Variáveis: NEC_LIRC (padrão /dev/lirc0), NEC_KEYMAP (padrão /etc/nec-remote.keymap).
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/lirc.h>
#include <linux/uinput.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define GLITCH_PULSE_US  400U // os pulsos do NEC têm 560 us; o ruído chega a ~330
#define GLITCH_SPACE_US  200U
#define GAP_US           15000U
#define RELEASE_MS       200
#define RELEASE_HOME_MS  700  // o ruído engole repetições seguidas: com 200 ms, o Home nunca chega aos 3 s do hold-exit
#define REPEAT_DELAY_MS  400
#define MAX_ITEMS        2048

struct keycode_entry {
    const char *name;
    uint16_t code;
};

static const struct keycode_entry KEYCODES[] = {
#include "nec-keycodes.inc"
    { NULL, 0 }
};

struct pulse_item {
    uint8_t is_pulse; // 1 = pulse, 0 = space
    uint32_t dur;
};

struct nec_event {
    uint8_t is_key; // 1 = key, 0 = rep
    uint16_t addr;
    uint8_t cmd;
};

static int lookup_keycode(const char *name) {
    for (size_t i = 0; KEYCODES[i].name != NULL; i++)
        if (strcmp(KEYCODES[i].name, name) == 0)
            return KEYCODES[i].code;
    char *end = NULL;
    long v = strtol(name, &end, 0);
    if (end && *end == '\0' && v > 0 && v < KEY_MAX)
        return (int)v;
    return -1;
}

static int load_keymap(const char *path, uint16_t *out_addr, int keymap[256]) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "nec-remote: não foi possível abrir %s: %s\n", path, strerror(errno));
        return -1;
    }
    for (int i = 0; i < 256; i++) keymap[i] = -1;
    bool has_addr = false;
    int count = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        char tok1[64], tok2[64];
        if (sscanf(line, "%63s %63s", tok1, tok2) != 2) continue;
        if (strcmp(tok1, "address") == 0) {
            *out_addr = (uint16_t)strtoul(tok2, NULL, 0);
            has_addr = true;
        } else {
            unsigned long cmd = strtoul(tok1, NULL, 0);
            int code = lookup_keycode(tok2);
            if (cmd > 255 || code < 0) {
                fprintf(stderr, "nec-remote: entrada inválida no keymap: %s %s\n", tok1, tok2);
                fclose(f);
                return -1;
            }
            if (keymap[cmd] < 0) count++;
            keymap[cmd] = code;
        }
    }
    fclose(f);
    if (!has_addr || count == 0) {
        fprintf(stderr, "nec-remote: keymap incompleto em %s\n", path);
        return -1;
    }
    return count;
}

// Filtro de ruído: pulso curto vira espaço, espaço curto entre pulsos é absorvido.
static size_t nec_clean(const struct pulse_item *in, size_t n, struct pulse_item *out) {
    struct pulse_item tmp[MAX_ITEMS];
    size_t tn = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t k = (in[i].is_pulse && in[i].dur < GLITCH_PULSE_US) ? 0 : in[i].is_pulse;
        if (tn > 0 && tmp[tn - 1].is_pulse == k) {
            tmp[tn - 1].dur += in[i].dur;
        } else if (tn < MAX_ITEMS) {
            tmp[tn++] = (struct pulse_item){ k, in[i].dur };
        }
    }
    size_t rn = 0;
    for (size_t i = 0; i < tn; i++) {
        if (!tmp[i].is_pulse && tmp[i].dur < GLITCH_SPACE_US && rn > 0) {
            out[rn - 1].dur += tmp[i].dur;
            continue;
        }
        if (rn > 0 && out[rn - 1].is_pulse == tmp[i].is_pulse) {
            out[rn - 1].dur += tmp[i].dur;
        } else if (rn < MAX_ITEMS) {
            out[rn++] = tmp[i];
        }
    }
    return rn;
}

static size_t nec_decode(const struct pulse_item *raw, size_t n, struct nec_event *out, size_t max_out) {
    struct pulse_item ev[MAX_ITEMS];
    size_t en = nec_clean(raw, n, ev);
    size_t on = 0;
    for (size_t i = 0; i + 1 < en && on < max_out; ) {
        if (ev[i].is_pulse && ev[i].dur > 8000 && ev[i].dur < 10000) {
            uint32_t s = ev[i + 1].dur;
            if (s > 3800 && s < 5200) {
                uint8_t bits[32];
                size_t nb = 0, j = i + 2;
                while (j + 1 < en && nb < 32 && ev[j].is_pulse) {
                    uint32_t sp = ev[j + 1].dur;
                    if (sp > 300 && sp < 800) bits[nb++] = 0;
                    else if (sp > 1300 && sp < 2000) bits[nb++] = 1;
                    else break;
                    j += 2;
                }
                if (nb == 32 || (nb == 31 && j + 1 >= en)) {
                    while (nb < 32) bits[nb++] = 1; // último espaço pode virar o gap
                    uint8_t b[4] = { 0, 0, 0, 0 };
                    for (int k = 0; k < 4; k++)
                        for (int m = 0; m < 8; m++)
                            b[k] |= (uint8_t)(bits[k * 8 + m] << m);
                    if ((b[2] ^ b[3]) == 0xFF) {
                        out[on++] = (struct nec_event){
                            .is_key = 1,
                            .addr = (uint16_t)((b[0] << 8) | b[1]),
                            .cmd = b[2],
                        };
                    }
                }
                i = j;
                continue;
            }
            if (s > 1900 && s < 2600) {
                out[on++] = (struct nec_event){ .is_key = 0 };
            }
        }
        i++;
    }
    return on;
}

#ifndef TEST_NEC_DECODE
static volatile sig_atomic_t running = 1;
static void on_sig(int s) { (void)s; running = 0; }

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int release_ms(int code) { return code == KEY_HOMEPAGE ? RELEASE_HOME_MS : RELEASE_MS; }

static void emit_key(int ufd, uint16_t code, int32_t value) {
    struct input_event ev[2];
    memset(ev, 0, sizeof(ev));
    ev[0].type = EV_KEY; ev[0].code = code; ev[0].value = value;
    ev[1].type = EV_SYN; ev[1].code = SYN_REPORT; ev[1].value = 0;
    ssize_t unused = write(ufd, ev, sizeof(ev));
    (void)unused;
}

static int create_uinput(const int keymap[256]) {
    int ufd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (ufd < 0) return -1;
    if (ioctl(ufd, UI_SET_EVBIT, EV_KEY) < 0) { close(ufd); return -1; }
    for (int i = 0; i < 256; i++) {
        if (keymap[i] >= 0) ioctl(ufd, UI_SET_KEYBIT, keymap[i]);
    }
    struct uinput_user_dev udev;
    memset(&udev, 0, sizeof(udev));
    snprintf(udev.name, sizeof(udev.name), "nec-2g4-remote");
    udev.id.bustype = BUS_VIRTUAL;
    udev.id.vendor = 0x1209;
    udev.id.product = 0x0b79;
    udev.id.version = 1;
    if (write(ufd, &udev, sizeof(udev)) != (ssize_t)sizeof(udev) ||
        ioctl(ufd, UI_DEV_CREATE) < 0) {
        close(ufd);
        return -1;
    }
    return ufd;
}

int main(void) {
    setvbuf(stderr, NULL, _IOLBF, 0);
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    const char *lirc_dev = getenv("NEC_LIRC");
    if (!lirc_dev || !*lirc_dev) lirc_dev = "/dev/lirc0";
    const char *keymap_file = getenv("NEC_KEYMAP");
    if (!keymap_file || !*keymap_file) keymap_file = "/etc/nec-remote.keymap";

    uint16_t addr = 0;
    int keymap[256];
    int nkeys = load_keymap(keymap_file, &addr, keymap);
    if (nkeys < 0) return 1;

    int lfd = open(lirc_dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (lfd < 0) {
        fprintf(stderr, "nec-remote: erro ao abrir %s: %s\n", lirc_dev, strerror(errno));
        return 1;
    }
    uint32_t mode = 0;
    if (ioctl(lfd, LIRC_GET_REC_MODE, &mode) < 0 || mode != LIRC_MODE_MODE2) {
        fprintf(stderr, "nec-remote: %s não está em modo MODE2 (%u)\n", lirc_dev, mode);
        close(lfd);
        return 1;
    }

    int ufd = create_uinput(keymap);
    if (ufd < 0) {
        fprintf(stderr, "nec-remote: erro ao criar uinput: %s\n", strerror(errno));
        close(lfd);
        return 1;
    }
    fprintf(stderr, "nec-remote: %s, endereço 0x%04x, %d teclas\n", lirc_dev, addr, nkeys);

    struct pulse_item buf[MAX_ITEMS];
    size_t nbuf = 0;
    int held = -1;
    int64_t t_press = 0, t_last = 0;

    while (running) {
        int timeout = -1;
        if (held >= 0) {
            int64_t rem = (t_last + release_ms(held)) - now_ms();
            timeout = rem > 0 ? (int)rem : 0;
        }
        struct pollfd pfd = { .fd = lfd, .events = POLLIN };
        int rc = poll(&pfd, 1, timeout);
        int64_t now = now_ms();
        if (rc < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (rc == 0) {
            if (held >= 0) { emit_key(ufd, (uint16_t)held, 0); held = -1; }
            continue;
        }
        uint32_t raw[1024];
        ssize_t n = read(lfd, raw, sizeof(raw));
        if (n <= 0) {
            if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
            break;
        }
        size_t count = (size_t)n / sizeof(uint32_t);
        for (size_t i = 0; i < count; i++) {
            uint32_t typ = raw[i] & LIRC_MODE2_MASK;
            uint32_t dur = raw[i] & LIRC_VALUE_MASK;
            if (typ == LIRC_MODE2_PULSE) {
                if (nbuf < MAX_ITEMS) buf[nbuf++] = (struct pulse_item){ 1, dur };
                continue;
            }
            if (typ == LIRC_MODE2_SPACE || typ == LIRC_MODE2_TIMEOUT) {
                if (nbuf < MAX_ITEMS) buf[nbuf++] = (struct pulse_item){ 0, dur };
                if (typ == LIRC_MODE2_TIMEOUT || dur >= GAP_US) {
                    struct nec_event evs[16];
                    size_t ne = nec_decode(buf, nbuf, evs, 16);
                    for (size_t k = 0; k < ne; k++) {
                        if (evs[k].is_key) {
                            int code = (evs[k].addr == addr) ? keymap[evs[k].cmd] : -1;
                            if (code < 0) {
                                fprintf(stderr, "código desconhecido: endereço 0x%04x cmd 0x%02x\n",
                                        evs[k].addr, evs[k].cmd);
                                continue;
                            }
                            if (held >= 0) emit_key(ufd, (uint16_t)held, 0);
                            emit_key(ufd, (uint16_t)code, 1);
                            held = code; t_press = now; t_last = now;
                        } else if (held >= 0 && now - t_last < release_ms(held) + 50) {
                            t_last = now;
                            if (now - t_press >= REPEAT_DELAY_MS)
                                emit_key(ufd, (uint16_t)held, 2);
                        }
                    }
                    nbuf = 0;
                }
            }
        }
    }

    if (held >= 0) emit_key(ufd, (uint16_t)held, 0);
    ioctl(ufd, UI_DEV_DESTROY);
    close(ufd);
    close(lfd);
    return 0;
}
#endif
