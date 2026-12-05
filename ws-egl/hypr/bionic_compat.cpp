/*
 * [hypr-android] Compatibility layer replacing libhybris' bionic-emulation
 * core (hybris/common/*) for a bionic-native host: android_dlopen/android_dlsym
 * are plain dlopen/dlsym here, libsync fences are resolved from the system,
 * and the tiny logging backend for upstream common/logging.h lives here too.
 */
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern "C" {
#include <hybris/common/binding.h>
}
#include <logging.h>

extern "C" {

/* --- android_dlopen family: bionic-native, nothing to emulate ------------- */

void *android_dlopen(const char *filename, int flag)
{
    return dlopen(filename, flag);
}

void *android_dlsym(void *handle, const char *symbol)
{
    return dlsym(handle, symbol);
}

int android_dlclose(void *handle)
{
    return dlclose(handle);
}

char *android_dlerror(void)
{
    return dlerror();
}

int android_dladdr(const void *addr, void *info)
{
    return dladdr(addr, (Dl_info *) info);
}

/* --- libsync fences ------------------------------------------------------- */
/* [hypr-android] bionic не экспортирует sync_wait из libc на всех уровнях,
 * а dlsym(RTLD_DEFAULT) рискует найти наш же экспорт (бесконечная рекурсия,
 * что и происходило — stack overflow). sync_file fd сигнализируется через
 * poll(POLLIN) — реализуем sync_wait напрямую, без symbol roulette. */

int sync_wait(int fd, int timeout)
{
    if (fd < 0)
        return -1;

    struct pollfd p = { .fd = fd, .events = POLLIN | POLLERR, .revents = 0 };
    int n = poll(&p, 1, timeout);
    if (n < 0)
        return -1;
    if (n == 0) {
        errno = ETIMEDOUT;
        return -1;
    }
    if (p.revents & POLLERR) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

int sync_merge(const char *name, int fd1, int fd2)
{
    /* не используется вендорным wayland-путём (нужен sync_merge ioctl) */
    (void) name;
    (void) fd1;
    close(fd2);
    return -1;
}

} /* extern "C" */
