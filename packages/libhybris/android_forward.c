/*
 * Glibc stand-in for libandroid.so or libnativewindow.so.
 *
 * aquamarine and eglplatform_wayland already have DT_NEEDED on those
 * sonames. The NDK copies are empty stubs (allocate is just "ret"), and
 * a glibc process cannot dlopen the real bionic library itself. This
 * file is built twice, once per soname. Each symbol forwards through
 * libhybris android_dlopen, which searches the Android library path and
 * never the glibc directory this file is installed in.
 *
 * Both builds open libnativewindow.so, not the device's libandroid.so.
 * On Android 16 that file is the framework library (hwui, the runtime)
 * and the Q linker aborts while walking it. The allocator entry points
 * are exported by libnativewindow.so, and that library does load.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>

#include <hybris/common/binding.h>

#ifndef ANDROID_LIB
#error ANDROID_LIB must name the bionic library to forward to
#endif

typedef struct AHardwareBuffer AHardwareBuffer;

typedef struct AHardwareBuffer_Desc {
	uint32_t width;
	uint32_t height;
	uint32_t layers;
	uint32_t format;
	uint64_t usage;
	uint32_t stride;
	uint32_t rfu0;
	uint64_t rfu1;
} AHardwareBuffer_Desc;

typedef struct ARect {
	int32_t left;
	int32_t top;
	int32_t right;
	int32_t bottom;
} ARect;

static void *handle;
static pthread_once_t once = PTHREAD_ONCE_INIT;

static int (*allocate)(const AHardwareBuffer_Desc *, AHardwareBuffer **);
static void (*acquire)(AHardwareBuffer *);
static void (*release)(AHardwareBuffer *);
static void (*describe)(const AHardwareBuffer *, AHardwareBuffer_Desc *);
static int (*lock)(AHardwareBuffer *, uint64_t, int32_t, const ARect *, void **);
static int (*unlock)(AHardwareBuffer *, int32_t *);
static int (*is_supported)(const AHardwareBuffer_Desc *);
#ifdef EXPORT_GET_NATIVE_HANDLE
static const void *(*get_native_handle)(AHardwareBuffer *);
#endif

static void resolve(void)
{
	handle = android_dlopen(ANDROID_LIB, RTLD_NOW);
	if (!handle) {
		fprintf(stderr, "libhybris shim: android_dlopen(%s) failed: %s\n",
			ANDROID_LIB, android_dlerror());
		return;
	}
	allocate = android_dlsym(handle, "AHardwareBuffer_allocate");
	acquire = android_dlsym(handle, "AHardwareBuffer_acquire");
	release = android_dlsym(handle, "AHardwareBuffer_release");
	describe = android_dlsym(handle, "AHardwareBuffer_describe");
	lock = android_dlsym(handle, "AHardwareBuffer_lock");
	unlock = android_dlsym(handle, "AHardwareBuffer_unlock");
	is_supported = android_dlsym(handle, "AHardwareBuffer_isSupported");
#ifdef EXPORT_GET_NATIVE_HANDLE
	get_native_handle = android_dlsym(handle, "AHardwareBuffer_getNativeHandle");
#endif
}

static void ready(void)
{
	pthread_once(&once, resolve);
}

int AHardwareBuffer_allocate(const AHardwareBuffer_Desc *desc, AHardwareBuffer **out)
{
	ready();
	if (!allocate)
		return -1;
	return allocate(desc, out);
}

void AHardwareBuffer_acquire(AHardwareBuffer *buffer)
{
	ready();
	if (acquire)
		acquire(buffer);
}

void AHardwareBuffer_release(AHardwareBuffer *buffer)
{
	ready();
	if (release)
		release(buffer);
}

void AHardwareBuffer_describe(const AHardwareBuffer *buffer, AHardwareBuffer_Desc *out)
{
	ready();
	if (describe)
		describe(buffer, out);
}

int AHardwareBuffer_lock(AHardwareBuffer *buffer, uint64_t usage, int32_t fence,
			 const ARect *rect, void **out)
{
	ready();
	if (!lock)
		return -1;
	return lock(buffer, usage, fence, rect, out);
}

int AHardwareBuffer_unlock(AHardwareBuffer *buffer, int32_t *fence)
{
	ready();
	if (!unlock)
		return -1;
	return unlock(buffer, fence);
}

int AHardwareBuffer_isSupported(const AHardwareBuffer_Desc *desc)
{
	ready();
	if (!is_supported)
		return 0;
	return is_supported(desc);
}

#ifdef EXPORT_GET_NATIVE_HANDLE
const void *AHardwareBuffer_getNativeHandle(AHardwareBuffer *buffer)
{
	ready();
	if (!get_native_handle)
		return NULL;
	return get_native_handle(buffer);
}
#endif
