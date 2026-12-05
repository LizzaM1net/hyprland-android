/*
 * [hypr-android] bionic libc does not ship <sync/sync.h> in the NDK sysroot.
 * sync_wait() itself is provided by our bionic_compat.cpp (resolved from
 * libc/libsync.so at runtime) — this header only declares it for the
 * vendored libhybris code.
 */
#ifndef HYPR_ANDROID_SYNC_H
#define HYPR_ANDROID_SYNC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int sync_wait(int fd, int timeout);
int sync_merge(const char *name, int fd1, int fd2);

#ifdef __cplusplus
}
#endif

#endif
