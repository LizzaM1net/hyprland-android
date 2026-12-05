// wsegl-probe — минимальный wayland-egl клиент поверх ws-egl шима.
//
// Проверяет всю цепочку по ступеням, каждая печатает маркер в stdout:
//   [1] connect to Wayland (живой Hyprland)
//   [2] globals (wl_compositor, xdg_wm_base)
//   [3] xdg-window configured
//   [4] eglGetPlatformDisplay(EGL_PLATFORM_WAYLAND_KHR) — вход в обёртку
//   [5] eglInitialize — вендор, версии, расширения
//   [6] eglCreateWindowSurface(wl_surface) — КРИТИЧЕСКИЙ ШАГ: вендорский EGL
//       получает наш фейковый ANativeWindow (hybris wayland_window)
//   [7] surface принят
//   [8] makeCurrent + GL info (рендерим вендорским GLES в AHB-буферы)
//   [9] кадры: анимированный clear + eglSwapBuffers (throttle по frame
//       callback'ам композитора — логика hybris finishSwap)
//   [DONE] цепочка wayland→EGL→vendor работает end-to-end
//
// Сборка линкуется с НАШЕЙ build/ws-egl/libEGL.so (DT_NEEDED libEGL.so — на
// устройстве резолвится через LD_LIBRARY_PATH на каталог деплоя).
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern "C" {
#include <wayland-client.h>
#include <wayland-egl.h>
#include "xdg-shell-client-protocol.h"
}

static struct wl_compositor *compositor;
static struct xdg_wm_base   *wm_base;
static struct wl_surface    *surface;
static struct xdg_surface   *xdgs;
static struct xdg_toplevel  *toplevel;
static int configured;
static int running = 1;

static void wm_ping(void *, struct xdg_wm_base *b, uint32_t serial) { xdg_wm_base_pong(b, serial); }
static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xdg_configure(void *, struct xdg_surface *s, uint32_t serial)
{
    xdg_surface_ack_configure(s, serial);
    configured = 1;
}
static const struct xdg_surface_listener xdg_listener = { xdg_configure };

static void tl_configure(void *, struct xdg_toplevel *, int32_t w, int32_t h, struct wl_array *states)
{
    (void) w; (void) h; (void) states;
}
static void tl_close(void *, struct xdg_toplevel *) { running = 0; }
static const struct xdg_toplevel_listener tl_listener = { tl_configure, tl_close, NULL, NULL };

static void registry(void *, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver)
{
    if (!strcmp(iface, "wl_compositor"))
        compositor = (wl_compositor *) wl_registry_bind(reg, name, &wl_compositor_interface, 1);
    else if (!strcmp(iface, "xdg_wm_base"))
        wm_base = (xdg_wm_base *) wl_registry_bind(reg, name, &xdg_wm_base_interface, 1);
}
static const struct wl_registry_listener reg_listener = { registry, NULL };

int main()
{
    printf("[1] wl_display_connect\n"); fflush(stdout);
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) { printf("FAIL: connect\n"); return 1; }

    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);
    printf("[2] compositor=%p wm_base=%p\n", (void *) compositor, (void *) wm_base); fflush(stdout);
    if (!compositor || !wm_base) { printf("FAIL: globals\n"); return 1; }

    surface = wl_compositor_create_surface(compositor);
    xdgs = xdg_wm_base_get_xdg_surface(wm_base, surface);
    xdg_surface_add_listener(xdgs, &xdg_listener, NULL);
    toplevel = xdg_surface_get_toplevel(xdgs);
    xdg_toplevel_add_listener(toplevel, &tl_listener, NULL);
    xdg_toplevel_set_title(toplevel, "wsegl-probe");
    wl_surface_commit(surface);
    int spins = 0;
    while (!configured && spins++ < 100 && wl_display_dispatch(display) >= 0) {}
    printf("[3] configured=%d\n", configured); fflush(stdout);
    if (!configured) { printf("FAIL: configure\n"); return 1; }

    printf("[4] eglGetPlatformDisplay(EGL_PLATFORM_WAYLAND_KHR)\n"); fflush(stdout);
    auto getpd = (PFNEGLGETPLATFORMDISPLAYEXTPROC) eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay dpy = getpd ? getpd(EGL_PLATFORM_WAYLAND_KHR, display, NULL)
                           : eglGetDisplay((EGLNativeDisplayType) display);
    if (dpy == EGL_NO_DISPLAY) { printf("FAIL: no display\n"); return 1; }
    EGLint maj = 0, min = 0;
    if (!eglInitialize(dpy, &maj, &min)) { printf("FAIL: init 0x%x\n", eglGetError()); return 1; }
    printf("[5] EGL %d.%d vendor='%s' client_apis='%s'\n",
           maj, min, eglQueryString(dpy, EGL_VENDOR), eglQueryString(dpy, EGL_CLIENT_APIS));
    printf("    ext='%s'\n", eglQueryString(dpy, EGL_EXTENSIONS)); fflush(stdout);

    EGLConfig cfg = nullptr;
    EGLint n = 0;
    const EGLint cattr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE,
    };
    if (!eglChooseConfig(dpy, cattr, &cfg, 1, &n) || n < 1) { printf("FAIL: config\n"); return 1; }

    printf("[6] eglCreateWindowSurface(wl_egl_window) — fake ANativeWindow, критический шаг\n"); fflush(stdout);
    /* wayland-egl контракт: eglCreateWindowSurface ждёт wl_egl_window* (не сырой wl_surface!) */
    struct wl_egl_window *win = wl_egl_window_create(surface, 900, 2000);
    if (!win) { printf("FAIL: wl_egl_window_create\n"); return 1; }
    EGLSurface es = eglCreateWindowSurface(dpy, cfg, (EGLNativeWindowType) win, NULL);
    if (es == EGL_NO_SURFACE) { printf("FAIL: window surface 0x%x\n", eglGetError()); return 1; }
    printf("[7] EGLSurface=%p — вендор принял наш window\n", (void *) es); fflush(stdout);

    const EGLint cattr2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, cattr2);
    if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, es, es, ctx)) {
        printf("FAIL: context/current 0x%x\n", eglGetError());
        return 1;
    }
    printf("[8] GL vendor='%s' renderer='%s' version='%s'\n",
           glGetString(GL_VENDOR), glGetString(GL_RENDERER), glGetString(GL_VERSION)); fflush(stdout);

    // 90 кадров анимированного clear — throttle через frame callbacks шима;
    // на стороне композитора видно в AQ_PANEL_RECORD, глазами — цвет заливки.
    for (int i = 0; i < 90 && running; i++) {
        float t = (float) i / 90.0f;
        glClearColor(0.1f + 0.6f * t, 0.25f + 0.2f * (1.0f - t), 1.0f - 0.5f * t, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!eglSwapBuffers(dpy, es)) {
            printf("FAIL: swap на кадре %d, 0x%x\n", i, eglGetError());
            return 1;
        }
        if (i % 30 == 0) { printf("[9] frame %d\n", i); fflush(stdout); }
    }
    printf("[DONE] цепочка wayland → ws-egl → vendor EGL → Hyprland работает\n"); fflush(stdout);

    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(dpy, es);
    eglDestroyContext(dpy, ctx);
    eglTerminate(dpy);
    wl_egl_window_destroy(win);
    return 0;
}
