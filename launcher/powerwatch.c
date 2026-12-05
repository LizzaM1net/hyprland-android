// powerwatch — долгое удержание кнопки питания открывает меню сессии (hypr-menu), как в Android:
// порог hold_ms достигнут во время удержания → запускаем menu.sh (один раз на удержание).
// Короткое нажатие игнорируется (резервируем под «погасить экран»).
// Запускается лаунчером рядом с keywatch (тот смотрит громкость-вниз → аварийный выход).
// Сборка: scripts/deploy.sh → bin/powerwatch. Использование: powerwatch [/dev/input/eventN] [hold_ms]
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(int argc, char** argv) {
    const char* dev     = argc > 1 ? argv[1] : "/dev/input/event0";
    long        hold_ms = argc > 2 ? atol(argv[2]) : 700;
    const char* script  = argc > 3 ? argv[3] : "/data/local/tmp/hypr/menu/menu.sh";

    // O_NONBLOCK обязателен: иначе осушающий read() блокируется до отпускания кнопки,
    // и проверка порога удержания (после poll) не выполняется вовсе
    int fd = open(dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "powerwatch: cannot open %s\n", dev);
        return 1;
    }

    int         pressed = 0;
    int         fired   = 0;   // одно срабатывание на удержание
    long long   down_ms = 0;
    struct pollfd pf    = {fd, POLLIN, 0};

    for (;;) {
        int r = poll(&pf, 1, pressed ? 50 : -1);
        if (pressed && !fired && now_ms() - down_ms >= hold_ms) {
            fired = 1;
            if (fork() == 0) {
                setsid();
                execl("/system/bin/sh", "sh", script, (char*)NULL);
                _exit(127);
            }
        }
        if (r <= 0)
            continue; // таймаут poll'а — держим палец дальше

        struct input_event ev;
        while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type != EV_KEY || ev.code != KEY_POWER)
                continue;
            if (ev.value == 1 && !pressed) {
                pressed = 1;
                fired   = 0;
                down_ms = now_ms();
            } else if (ev.value == 0 && pressed) {
                pressed = 0; // короткое нажатие — ничего не делаем
            }
        }
    }
}
