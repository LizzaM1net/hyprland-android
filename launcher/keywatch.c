// keywatch — аварийный выход на самом устройстве: удержание «громкость-вниз» HOLD_MS мс посылает SIGTERM
// процессу (по имени), если через 3 с он жив — SIGKILL. Не зависит от композитора (работает и при зависшем GPU).
// Сборка: scripts/deploy.sh (NDK). Запуск: keywatch [/dev/input/eventN] [имя процесса] [hold_ms]
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static pid_t find_pid(const char* name) {
    DIR* d = opendir("/proc");
    if (!d)
        return 0;
    struct dirent* e;
    pid_t           found = 0;
    while ((e = readdir(d)) && !found) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9')
            continue;
        char p[128], comm[128] = {};
        snprintf(p, sizeof(p), "/proc/%s/comm", e->d_name);
        FILE* f = fopen(p, "r");
        if (!f)
            continue;
        if (fgets(comm, sizeof(comm), f)) {
            comm[strcspn(comm, "\n")] = '\0';
            if (!strcmp(comm, name))
                found = (pid_t)atoi(e->d_name);
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

int main(int argc, char** argv) {
    const char* dev      = argc > 1 ? argv[1] : "/dev/input/event0";
    const char* procname = argc > 2 ? argv[2] : "Hyprland";
    long        hold_ms  = argc > 3 ? atol(argv[3]) : 5000;
    int         fd       = open(dev, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "keywatch: cannot open %s\n", dev);
        return 1;
    }
    int         pressed = 0;
    long long   downAt  = 0;
    struct pollfd pf     = {fd, POLLIN, 0};
    for (;;) {
        int  r    = poll(&pf, 1, pressed ? 100 : -1);
        long now  = now_ms();
        if (r > 0) {
            struct input_event ev[64];
            ssize_t            n = read(fd, ev, sizeof(ev));
            if (n <= 0)
                continue;
            for (ssize_t i = 0; i < n / sizeof(ev[0]); i++) {
                if (ev[i].type != EV_KEY || ev[i].code != KEY_VOLUMEDOWN)
                    continue;
                if (ev[i].value == 1 && !pressed) {
                    pressed = 1;
                    downAt  = now;
                } else if (ev[i].value == 0)
                    pressed = 0;
            }
        }
        if (pressed && now - downAt >= hold_ms) {
            pid_t pid = find_pid(procname);
            if (pid) {
                fprintf(stderr, "keywatch: %s held %ld ms, terminating pid %d\n", dev, now - downAt, pid);
                kill(pid, SIGTERM);
                for (int i = 0; i < 30 && find_pid(procname); i++)
                    usleep(100000);
                if (find_pid(procname))
                    kill(find_pid(procname), SIGKILL);
            }
            pressed = 0;
        }
    }
}
