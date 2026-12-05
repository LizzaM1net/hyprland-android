/*
 * [hypr-android] Compatibility layer replacing libhybris' bionic-emulation
 * core (hybris/common/*) for a bionic-native host: android_dlopen/android_dlsym
 * are plain dlopen/dlsym here, libsync fences are resolved from the system,
 * and the tiny logging backend for upstream common/logging.h lives here too.
 */
#include <dlfcn.h>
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
/* bionic does not export sync_wait from libc on all levels; resolve it from
 * the process first (libc or an already-loaded lib), then from libsync.so. */

typedef int (*sync_wait_fn)(int fd, int timeout);
typedef int (*sync_merge_fn)(const char *name, int fd1, int fd2);

static sync_wait_fn  _sync_wait  = NULL;
static sync_merge_fn _sync_merge = NULL;

static void _init_sync(void)
{
    _sync_wait = (sync_wait_fn) dlsym(RTLD_DEFAULT, "sync_wait");
    _sync_merge = (sync_merge_fn) dlsym(RTLD_DEFAULT, "sync_merge");
    if (!_sync_wait || !_sync_merge) {
        void *h = dlopen("libsync.so", RTLD_LAZY | RTLD_LOCAL);
        if (h) {
            if (!_sync_wait)
                _sync_wait = (sync_wait_fn) dlsym(h, "sync_wait");
            if (!_sync_merge)
                _sync_merge = (sync_merge_fn) dlsym(h, "sync_merge");
        }
    }
}

int sync_wait(int fd, int timeout)
{
    if (!_sync_wait)
        _init_sync();
    if (!_sync_wait) {
        close(fd);
        return -1;
    }
    return _sync_wait(fd, timeout);
}

int sync_merge(const char *name, int fd1, int fd2)
{
    if (!_sync_merge)
        _init_sync();
    if (!_sync_merge)
        return -1;
    return _sync_merge(name, fd1, fd2);
}

} /* extern "C" */
