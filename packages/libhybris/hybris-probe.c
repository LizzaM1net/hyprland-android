/* Loads the phone's bionic libnativewindow through libhybris, then through the
 * glibc shim, and asks the real allocator whether a small buffer is supported.
 * Does not create a window and does not talk to surfaceflinger's client API
 * beyond that query. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#include <hybris/common/binding.h>

struct Desc {
	uint32_t width;
	uint32_t height;
	uint32_t layers;
	uint32_t format;
	uint64_t usage;
	uint32_t stride;
	uint32_t rfu0;
	uint64_t rfu1;
};

static void report(const char *what, void *handle, char *(*err)(void))
{
	if (handle)
		printf("%s: %p\n", what, handle);
	else
		printf("%s: FAILED %s\n", what, err() ? err() : "(no error string)");
}

static void on_signal(int sig)
{
	const char *name = sig == SIGABRT ? "SIGABRT\n" : sig == SIGSEGV ? "SIGSEGV\n" : "SIGNAL\n";
	write(2, name, strlen(name));
	_exit(128 + sig);
}

static void print_mapped(const char *needle)
{
	FILE *maps = fopen("/proc/self/maps", "r");
	char line[512];
	if (!maps)
		return;
	while (fgets(line, sizeof line, maps)) {
		if (strstr(line, needle))
			fputs(line, stdout);
	}
	fclose(maps);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);
	signal(SIGABRT, on_signal);
	signal(SIGSEGV, on_signal);
	signal(SIGBUS, on_signal);

	/* The device's libandroid.so is the framework library. The Q linker
	 * aborts while walking it. The allocator symbols are in libnativewindow. */
	void *nativewindow = android_dlopen("libnativewindow.so", RTLD_NOW);
	report("android_dlopen libnativewindow.so", nativewindow, android_dlerror);
	void *egl = android_dlopen("libEGL.so", RTLD_NOW);
	report("android_dlopen libEGL.so", egl, android_dlerror);

	void *shim = dlopen("libandroid.so", RTLD_NOW);
	report("glibc dlopen shim libandroid.so", shim, dlerror);

	int (*is_supported)(const struct Desc *) = NULL;
	if (shim)
		is_supported = dlsym(shim, "AHardwareBuffer_isSupported");
	printf("shim AHardwareBuffer_isSupported: %p\n", (void *)is_supported);

	/* The allocator query is the useful result even when vendor EGL did not load. */
	if (nativewindow && is_supported) {
		struct Desc desc = {
			.width = 64,
			.height = 64,
			.layers = 1,
			.format = 1,   /* AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM */
			.usage = 0x100 /* AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE */
		};
		printf("AHardwareBuffer_isSupported(64x64 RGBA) = %d\n", is_supported(&desc));
	}
	printf("--- mapped ---\n");
	print_mapped("libandroid.so");
	print_mapped("libnativewindow.so");
	print_mapped("libEGL");

	/* After the shim result, so a display connect cannot hide it.
	 * No window and no DRM master: a 1x1 pbuffer is enough to make a GLES
	 * context current on the vendor driver. */
	int initialized = 0;
	void *ctx = NULL;
	if (egl) {
		typedef int EGLint;
		typedef unsigned int EGLBoolean;
		typedef void *EGLDisplay;
		typedef void *EGLConfig;
		typedef void *EGLContext;
		typedef void *EGLSurface;
		const char *(*query)(EGLDisplay, EGLint) = android_dlsym(egl, "eglQueryString");
		EGLDisplay (*get_display)(void *) = android_dlsym(egl, "eglGetDisplay");
		EGLBoolean (*initialize)(EGLDisplay, EGLint *, EGLint *) = android_dlsym(egl, "eglInitialize");
		EGLint (*get_error)(void) = android_dlsym(egl, "eglGetError");
		EGLBoolean (*choose)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *) =
			android_dlsym(egl, "eglChooseConfig");
		EGLContext (*create_context)(EGLDisplay, EGLConfig, EGLContext, const EGLint *) =
			android_dlsym(egl, "eglCreateContext");
		EGLSurface (*create_pbuffer)(EGLDisplay, EGLConfig, const EGLint *) =
			android_dlsym(egl, "eglCreatePbufferSurface");
		EGLBoolean (*make_current)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) =
			android_dlsym(egl, "eglMakeCurrent");
		printf("eglGetDisplay: %p\n", (void *)get_display);
		printf("eglInitialize: %p\n", (void *)initialize);
		EGLDisplay dpy = get_display ? get_display(NULL) : NULL;
		printf("eglGetDisplay(DEFAULT) = %p\n", dpy);
		EGLint major = 0, minor = 0;
		if (dpy && initialize && initialize(dpy, &major, &minor)) {
			initialized = 1;
			printf("eglInitialize = %d.%d\n", major, minor);
			if (query) {
				const char *vendor = query(dpy, 0x3053);
				const char *version = query(dpy, 0x3054);
				const char *apis = query(dpy, 0x308D);
				printf("EGL_VENDOR = %s\n", vendor ? vendor : "(null)");
				printf("EGL_VERSION = %s\n", version ? version : "(null)");
				printf("EGL_CLIENT_APIS = %s\n", apis ? apis : "(null)");
			}
			/* GLES3, 8-bit color. EGL_OPENGL_ES3_BIT, EGL_RED/GREEN/BLUE_SIZE. */
			const EGLint attrs[] = {
				0x3040, 0x00000040, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3038
			};
			EGLConfig cfg = NULL;
			EGLint n = 0;
			if (choose && choose(dpy, attrs, &cfg, 1, &n) && n > 0) {
				const EGLint ctx_attrs[] = {0x3098, 3, 0x3038};
				ctx = create_context ? create_context(dpy, cfg, NULL, ctx_attrs) : NULL;
				printf("eglCreateContext = %p\n", ctx);
				if (!ctx)
					printf("eglCreateContext error 0x%x\n", get_error ? get_error() : -1);
				else if (make_current && make_current(dpy, NULL, NULL, ctx))
					printf("eglMakeCurrent(surfaceless) = 1\n");
				else {
					const EGLint pbuf[] = {0x3057, 1, 0x3056, 1, 0x3038};
					EGLSurface surf = create_pbuffer ? create_pbuffer(dpy, cfg, pbuf) : NULL;
					printf("eglCreatePbufferSurface = %p\n", surf);
					if (surf && make_current && make_current(dpy, surf, surf, ctx))
						printf("eglMakeCurrent(pbuffer) = 1\n");
					else
						printf("eglMakeCurrent error 0x%x\n", get_error ? get_error() : -1);
				}
			} else
				printf("eglChooseConfig error 0x%x n=%d\n", get_error ? get_error() : -1, n);
		} else
			printf("eglInitialize FAILED 0x%x\n", get_error ? get_error() : -1);
		printf("--- mapped after EGL ---\n");
		print_mapped("powervr");
		print_mapped("libGLESv2");
	}
	return (nativewindow && egl && is_supported && initialized && ctx) ? 0 : 1;
}
