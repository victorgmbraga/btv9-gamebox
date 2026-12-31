// BTV9: segurar o botão Xbox (BTN_MODE) por 5 s (8BitDo: 1,5 s), ou o Home do controle remoto
// (KEY_HOMEPAGE no nec-2g4-remote) por 3 s, fecha o jogo ou app em execução, voltando ao
// menu. O Home também pede ao launcher para abrir na tela inicial. Usa inotify em /dev/input e poll() sem acordar em idle (zero polling).
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define HOLD_MS_DEFAULT   5000
#define HOLD_MS_8BITDO    1500
#define VENDOR_8BITDO     0x2DC8
#define REMOTE_NAME       "nec-2g4-remote"
#define REMOTE_HOLD_MS    3000
#define LAUNCHER_HOME     "/run/btv9-launcher/inicio" // a pasta só existe com o launcher em uso
#define MAX_DEVS          32

static const char *const GAMES[] = {
    "cage", "retroarch", "dsda-doom", "scummvm", "quakespasm", "openttd",
    "sm64", "Lighthouse", "mupen64plus", "kodi.bin", "gta2.aarch64", "re3",
    "reVC", "OpenLara", "devilutionx", "pd.arm64", "wipegame", "zelda3", "smw", "sm",
    "NuWorld", "nuvio", "nfsu2-vita", "mptrinity", NULL
};

struct watch_dev {
    int fd;
    dev_t rdev;
    uint16_t code;
    int64_t hold_ms;
    bool pressed;
    bool fired;
    int64_t pressed_at;
};

static struct watch_dev devs[MAX_DEVS];
static int ndevs = 0;
static volatile sig_atomic_t running = 1;

static void on_sig(int s) { (void)s; running = 0; }

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static bool test_bit(const unsigned long *bits, unsigned int bit) {
    const unsigned int bpl = sizeof(unsigned long) * 8;
    return (bits[bit / bpl] & (1UL << (bit % bpl))) != 0;
}

static bool already_open(dev_t rdev) {
    for (int i = 0; i < ndevs; i++)
        if (devs[i].rdev == rdev) return true;
    return false;
}

static void try_add_device(const char *path) {
    if (ndevs >= MAX_DEVS) return;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;

    struct stat st;
    if (fstat(fd, &st) != 0 || already_open(st.st_rdev)) {
        close(fd);
        return;
    }

    char name[128] = "";
    ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);

    uint16_t code = 0;
    int64_t hold_ms = HOLD_MS_DEFAULT;

    if (strcmp(name, REMOTE_NAME) == 0) {
        code = KEY_HOMEPAGE;
        hold_ms = REMOTE_HOLD_MS;
    } else {
        unsigned long keybits[(KEY_MAX / (sizeof(unsigned long) * 8)) + 1];
        memset(keybits, 0, sizeof(keybits));
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0 &&
            test_bit(keybits, BTN_MODE)) {
            struct input_id id;
            memset(&id, 0, sizeof(id));
            if (ioctl(fd, EVIOCGID, &id) == 0 && id.vendor == VENDOR_8BITDO)
                hold_ms = HOLD_MS_8BITDO;
            code = BTN_MODE;
        }
    }

    if (!code) {
        close(fd);
        return;
    }

    devs[ndevs++] = (struct watch_dev){
        .fd = fd, .rdev = st.st_rdev, .code = code, .hold_ms = hold_ms
    };
}

static void scan_input_dir(void) {
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *de;
    char path[300];
    while ((de = readdir(d)) != NULL) {
        if (strncmp(de->d_name, "event", 5) != 0 || !isdigit((unsigned char)de->d_name[5]))
            continue;
        snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
        try_add_device(path);
    }
    closedir(d);
}

static void remove_dev(int idx) {
    close(devs[idx].fd);
    devs[idx] = devs[--ndevs];
}

static bool is_game_comm(const char *comm) {
    for (int i = 0; GAMES[i]; i++)
        if (strcmp(comm, GAMES[i]) == 0) return true;
    return false;
}

static void close_game(void) {
    DIR *d = opendir("/proc");
    if (!d) return;
    struct dirent *de;
    char path[300], comm[64];
    while ((de = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)de->d_name[0])) continue;
        snprintf(path, sizeof(path), "/proc/%s/comm", de->d_name);
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        ssize_t n = read(fd, comm, sizeof(comm) - 1);
        close(fd);
        if (n <= 0) continue;
        while (n > 0 && (comm[n - 1] == '\n' || comm[n - 1] == '\r')) n--;
        comm[n] = '\0';
        if (is_game_comm(comm)) {
            pid_t pid = (pid_t)strtol(de->d_name, NULL, 10);
            if (pid > 1) kill(pid, SIGTERM);
        }
    }
    closedir(d);
}

static void ask_home(void) {
    int fd = open(LAUNCHER_HOME, O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd >= 0) close(fd);
}

static void handle_inotify(int ifd) {
    char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
    for (;;) {
        ssize_t len = read(ifd, buf, sizeof(buf));
        if (len <= 0) break;
        for (char *p = buf; p < buf + len; ) {
            struct inotify_event *ev = (struct inotify_event *)p;
            if (ev->len > 0 && strncmp(ev->name, "event", 5) == 0 &&
                isdigit((unsigned char)ev->name[5])) {
                char path[300];
                snprintf(path, sizeof(path), "/dev/input/%s", ev->name);
                try_add_device(path);
            }
            p += sizeof(*ev) + ev->len;
        }
    }
}

int main(void) {
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    int ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ifd >= 0)
        inotify_add_watch(ifd, "/dev/input", IN_CREATE | IN_ATTRIB);

    scan_input_dir();

    while (running) {
        struct pollfd pfds[MAX_DEVS + 1];
        int npfds = 0;
        if (ifd >= 0) {
            pfds[npfds++] = (struct pollfd){ .fd = ifd, .events = POLLIN };
        }
        int64_t now = now_ms();
        int timeout = -1; // dorme indefinidamente enquanto nenhum botão estiver segurado
        for (int i = 0; i < ndevs; i++) {
            pfds[npfds++] = (struct pollfd){ .fd = devs[i].fd, .events = POLLIN };
            if (devs[i].pressed && !devs[i].fired) {
                int64_t rem = devs[i].hold_ms - (now - devs[i].pressed_at);
                if (rem < 0) rem = 0;
                if (timeout < 0 || rem < timeout) timeout = (int)rem;
            }
        }
        if (ifd < 0 && (timeout < 0 || timeout > 3000)) timeout = 3000;

        int polled = ndevs; // os que entrarem abaixo, no inotify, ainda não têm posição preenchida em pfds
        int rc = poll(pfds, (nfds_t)npfds, timeout);
        if (rc < 0) {
            if (errno == EINTR) continue;
            break;
        }

        int off = 0;
        if (ifd >= 0) {
            if (pfds[0].revents & POLLIN) handle_inotify(ifd);
            off = 1;
        } else {
            scan_input_dir();
        }

        now = now_ms();
        for (int i = polled - 1; i >= 0; i--) {
            short rev = pfds[i + off].revents;
            if (rev & (POLLERR | POLLHUP | POLLNVAL)) {
                remove_dev(i);
                continue;
            }
            if (!(rev & POLLIN)) continue;
            struct input_event evs[64];
            ssize_t n = read(devs[i].fd, evs, sizeof(evs));
            if (n < 0) {
                if (errno != EAGAIN && errno != EINTR) remove_dev(i);
                continue;
            }
            size_t count = (size_t)n / sizeof(evs[0]);
            for (size_t j = 0; j < count; j++) {
                if (evs[j].type != EV_KEY || evs[j].code != devs[i].code) continue;
                if (evs[j].value == 1) {
                    devs[i].pressed = true;
                    devs[i].fired = false;
                    devs[i].pressed_at = now;
                } else if (evs[j].value == 0) {
                    devs[i].pressed = false;
                    devs[i].fired = false;
                }
                // value == 2 (repetição de teclado) mantém o aperto
            }
        }

        now = now_ms();
        for (int i = 0; i < ndevs; i++) {
            if (devs[i].pressed && !devs[i].fired && now - devs[i].pressed_at >= devs[i].hold_ms) {
                if (devs[i].code == KEY_HOMEPAGE) ask_home(); // antes de fechar: o launcher lê ao voltar
                close_game();
                devs[i].fired = true;
            }
        }
    }

    for (int i = 0; i < ndevs; i++) close(devs[i].fd);
    if (ifd >= 0) close(ifd);
    return 0;
}
