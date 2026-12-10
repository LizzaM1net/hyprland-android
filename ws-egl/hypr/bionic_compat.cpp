/*
 * [hypr-android] android_dlopen/android_dlsym, libsync fences, and the tiny
 * logging backend for upstream common/logging.h.
 *
 * The bionic build of this tree is already on Android's linker, so
 * android_dlopen is plain dlopen. The glibc build defines WS_EGL_HYBRIS and
 * does not: libhybris-common's android_dlopen is what loads vendor libEGL.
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

/* --- android_dlopen family ------------------------------------------------ */

#ifndef WS_EGL_HYBRIS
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
#endif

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

/* --- bionic errno TLS on glibc threads -------------------------------------
 * [hypr-android] Bionic libc reads errno through TLS slot 1:
 *   tp = tpidr_el0; blk = *(tp + 8); errno = blk + 0x308.
 * On glibc threads slot 1 is an unused (zero) word of glibc's own TLS, so the
 * first failing bionic syscall on a secondary thread dereferences NULL+0x308
 * and dies — vendor mapper/DDK/binder chains probe devices that legitimately
 * fail, which is exactly how quickshell's render thread crashed. glibc does
 * not use that word — threads survive with it set (validated: glibc hammer,
 * real bionic __errno read/write, AHB allocate after install) — so we install
 * a private block per thread. No-op in the bionic build: there tp *is* the
 * bionic TLS and slot 1 is owned by bionic itself. */
extern "C" void hypr_bionic_tls_install(void)
{
#ifdef WS_EGL_HYBRIS
#if defined(__aarch64__)
	void *tp;
	__asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
	void **slot = (void **)((char *)tp + 8);
	if (*slot == NULL)
		*slot = calloc(1, 0x1000);
#endif
#endif
}

} /* extern "C" */
