// egl-probe: bisect the client EGL chain inside the glibc chroot.
// Usage: egl-probe [step 1..4]
//  1: dlopen glvnd libEGL.so.1 (glibc)
//  2: eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS) — forces vendor load
//     via __EGL_VENDOR_LIBRARY_FILENAMES -> libEGLws.so -> android_dlopen("libEGL.so")
//  3: android_dlopen("libEGL.so") directly through libhybris-common
//  4: full: platform display (WAYLAND) + make context current
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>

typedef EGLDisplay (*PFN_GetPlatformDisplay)(EGLenum, void *, const EGLAttrib *);

int main(int argc, char **argv)
{
    int step = argc > 1 ? atoi(argv[1]) : 4;
    printf("step %d: LIBEGL=%s LIBGLESV2=%s HYBRIS_LIBGLESV2=%s HYBRIS_EGLPLATFORM=%s\n",
           step,
           getenv("LIBEGL") ? getenv("LIBEGL") : "(unset)",
           getenv("LIBGLESV2") ? getenv("LIBGLESV2") : "(unset)",
           getenv("HYBRIS_LIBGLESV2") ? getenv("HYBRIS_LIBGLESV2") : "(unset)",
           getenv("HYBRIS_EGLPLATFORM") ? getenv("HYBRIS_EGLPLATFORM") : "(unset)");

    if (step == 3) {
        // bypass glvnd entirely: android_dlopen via libhybris-common
        void *hc = dlopen("libhybris-common.so.1", RTLD_NOW);
        printf("dlopen libhybris-common.so.1: %p (%s)\n", hc, hc ? "ok" : dlerror());
        if (!hc) return 1;
        void *(*adlopen)(const char *, int) = (void *(*)(const char *, int))dlsym(hc, "android_dlopen");
        printf("android_dlopen: %p\n", (void *)adlopen);
        if (!adlopen) return 1;
        const char *names[] = {
            "libEGL.so", "/system/lib64/libEGL.so",
            "libGLESv2.so", "libc.so", "liblog.so", "libnativewindow.so",
            NULL
        };
        for (int i = 0; names[i]; i++) {
            void *h = adlopen(names[i], RTLD_LAZY);
            printf("android_dlopen(%s): %p (%s)\n", names[i], h, h ? "ok" : dlerror());
        }
        return 0;
    }

    // step 1: load glvnd
    void *glvnd = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    printf("dlopen libEGL.so.1: %p (%s)\n", glvnd, glvnd ? "ok" : dlerror());
    if (!glvnd) return 1;

    if (step == 1) return 0;

    // step 2: force the vendor to load
    const char *exts = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    printf("eglQueryString(NO_DISPLAY): %s\n", exts ? exts : "(null)");
    if (!exts) {
        printf("eglGetError: 0x%x\n", eglGetError());
        return 2;
    }

    if (step == 2) return 0;

    // step 3/4: connect to the compositor and make a real context
    struct wl_display *dpy = wl_display_connect(NULL);
    printf("wl_display_connect: %p\n", (void *)dpy);
    if (!dpy) return 3;

    PFN_GetPlatformDisplay gpd =
        (PFN_GetPlatformDisplay)eglGetProcAddress("eglGetPlatformDisplayEXT");
    printf("eglGetPlatformDisplayEXT: %p\n", (void *)gpd);
    EGLDisplay ed = EGL_NO_DISPLAY;
    if (gpd) {
        ed = gpd(EGL_PLATFORM_WAYLAND_KHR, dpy, NULL);
    } else {
        ed = eglGetDisplay((EGLNativeDisplayType)dpy);
    }
    printf("EGLDisplay: %p\n", (void *)ed);
    if (ed == EGL_NO_DISPLAY) {
        printf("eglGetError: 0x%x\n", eglGetError());
        return 4;
    }
    EGLint major = 0, minor = 0;
    if (!eglInitialize(ed, &major, &minor)) {
        printf("eglInitialize failed, eglGetError: 0x%x\n", eglGetError());
        return 5;
    }
    printf("eglInitialize: %d.%d\n", major, minor);
    const char *v = eglQueryString(ed, EGL_VENDOR);
    const char *r = eglQueryString(ed, EGL_EXTENSIONS);
    printf("EGL_VENDOR: %s\n", v ? v : "(null)");
    printf("EGL display extensions: %s\n", r ? r : "(null)");
    return 0;
}
