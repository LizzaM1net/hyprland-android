// tear-egl — Wayland GLES2 vsync/tear test, без Qt.
// Тот же GPU-путь, что hypr-vsync: wayland-egl → ws-egl → dmabuf → Hyprland.
// Диагональный градиент + перпендикулярная белая полоса, полный damage,
// throttle через frame callback внутри eglSwapBuffers.
// Красная полоса снизу — выход по касанию.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern "C" {
#include <wayland-client.h>
#include <wayland-egl.h>
#include "xdg-shell-client-protocol.h"
}

static struct wl_display     *display;
static struct wl_compositor  *compositor;
static struct xdg_wm_base    *wm_base;
static struct wl_seat        *seat;
static struct wl_touch       *touch;
static struct wl_surface     *surface;
static struct xdg_surface    *xdgs;
static struct xdg_toplevel   *toplevel;
static struct wl_egl_window  *egl_win;

static int width = 420, height = 935;
static int configured;
static int running = 1;
static int need_resize;

static GLuint prog, a_pos, u_res, u_hue, u_t, u_fps;
static int fps_shown;
static int frames_in_sec;
static struct timespec fps_t0, start_t;

static void die(const char *m)
{
    fprintf(stderr, "tear-egl: FAIL %s\n", m);
    exit(1);
}

static double now_sec(const struct timespec *t0)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0->tv_sec) + (t.tv_nsec - t0->tv_nsec) * 1e-9;
}

static void wm_ping(void *, struct xdg_wm_base *b, uint32_t serial)
{
    xdg_wm_base_pong(b, serial);
}
static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xdg_configure(void *, struct xdg_surface *s, uint32_t serial)
{
    xdg_surface_ack_configure(s, serial);
    configured = 1;
}
static const struct xdg_surface_listener xdg_listener = { xdg_configure };

static void tl_configure(void *, struct xdg_toplevel *, int32_t w, int32_t h, struct wl_array *)
{
    if (w > 0 && h > 0 && (w != width || h != height)) {
        width = w;
        height = h;
        need_resize = 1;
    }
}
static void tl_close(void *, struct xdg_toplevel *) { running = 0; }
static void tl_bounds(void *, struct xdg_toplevel *, int32_t, int32_t) {}
static void tl_caps(void *, struct xdg_toplevel *, struct wl_array *) {}
static const struct xdg_toplevel_listener tl_listener = { tl_configure, tl_close, tl_bounds, tl_caps };

static int in_exit_btn(int x, int y)
{
    int bx = width / 2, by = height - 52, bw = 90, bh = 28;
    return x >= bx - bw && x <= bx + bw && y >= by - bh && y <= by + bh;
}

static void touch_down(void *, struct wl_touch *, uint32_t, uint32_t, struct wl_surface *,
                       int32_t, wl_fixed_t x, wl_fixed_t y)
{
    if (in_exit_btn(wl_fixed_to_int(x), wl_fixed_to_int(y)))
        running = 0;
}
static void touch_up(void *, struct wl_touch *, uint32_t, uint32_t, int32_t) {}
static void touch_motion(void *, struct wl_touch *, uint32_t, int32_t, wl_fixed_t, wl_fixed_t) {}
static void touch_frame(void *, struct wl_touch *) {}
static void touch_cancel(void *, struct wl_touch *) {}
static const struct wl_touch_listener touch_listener = {
    touch_down, touch_up, touch_motion, touch_frame, touch_cancel, NULL, NULL,
};

static void seat_caps(void *, struct wl_seat *s, uint32_t caps)
{
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) && !touch) {
        touch = wl_seat_get_touch(s);
        wl_touch_add_listener(touch, &touch_listener, NULL);
    }
}
static void seat_name(void *, struct wl_seat *, const char *) {}
static const struct wl_seat_listener seat_listener = { seat_caps, seat_name };

static void registry(void *, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver)
{
    if (!strcmp(iface, "wl_compositor")) {
        uint32_t v = ver > 4 ? 4 : ver;
        compositor = (wl_compositor *)wl_registry_bind(reg, name, &wl_compositor_interface, v);
    } else if (!strcmp(iface, "xdg_wm_base")) {
        uint32_t v = ver > 1 ? 1 : ver;
        wm_base = (xdg_wm_base *)wl_registry_bind(reg, name, &xdg_wm_base_interface, v);
        xdg_wm_base_add_listener(wm_base, &wm_listener, NULL);
    } else if (!strcmp(iface, "wl_seat") && !seat) {
        uint32_t v = ver > 3 ? 3 : ver;
        seat = (wl_seat *)wl_registry_bind(reg, name, &wl_seat_interface, v);
        wl_seat_add_listener(seat, &seat_listener, NULL);
    }
}
static const struct wl_registry_listener reg_listener = { registry, NULL };

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        fprintf(stderr, "shader: %s\n", log);
        die("compile");
    }
    return s;
}

static void init_gl()
{
    static const char *vs =
        "attribute vec2 a_pos;\n"
        "void main(){ gl_Position = vec4(a_pos, 0.0, 1.0); }\n";
    static const char *fs =
        "precision mediump float;\n"
        "uniform vec2 u_res;\n"
        "uniform float u_hue;\n"
        "uniform float u_t;\n"
        "uniform float u_fps;\n"
        "vec3 hsl(float h, float s, float l){\n"
        "  float c = (1.0 - abs(2.0*l - 1.0)) * s;\n"
        "  float hp = h * 6.0;\n"
        "  float x = c * (1.0 - abs(mod(hp, 2.0) - 1.0));\n"
        "  vec3 rgb = hp<1.0?vec3(c,x,0.0): hp<2.0?vec3(x,c,0.0): hp<3.0?vec3(0.0,c,x):\n"
        "             hp<4.0?vec3(0.0,x,c): hp<5.0?vec3(x,0.0,c): vec3(c,0.0,x);\n"
        "  return rgb + (l - 0.5*c);\n"
        "}\n"
        "void main(){\n"
        "  vec2 p = gl_FragCoord.xy;\n"
        "  float along = (p.x + p.y) / (u_res.x + u_res.y);\n"
        "  vec3 c0 = hsl(u_hue, 0.85, 0.55);\n"
        "  vec3 c1 = hsl(mod(u_hue + 0.33, 1.0), 0.9, 0.45);\n"
        "  vec3 c2 = hsl(mod(u_hue + 0.66, 1.0), 0.85, 0.35);\n"
        "  vec3 col = mix(c0, c1, clamp(along*2.0, 0.0, 1.0));\n"
        "  col = mix(col, c2, clamp(along*2.0 - 1.0, 0.0, 1.0));\n"
        "  float k = u_t * (u_res.x + u_res.y);\n"
        "  if (abs(p.x + p.y - k) < 5.0) col = vec3(1.0);\n"
        "  vec2 b = vec2(u_res.x*0.5, 52.0);\n"
        "  vec2 d = abs(p - vec2(b.x, b.y)) - vec2(90.0, 26.0);\n"
        "  if (max(d.x, d.y) < 0.0) col = vec3(0.78, 0.16, 0.16);\n"
        "  float bar = clamp(u_fps / 120.0, 0.0, 1.0) * 180.0;\n"
        "  if (p.y > u_res.y - 36.0 && p.x < 24.0 + bar && p.x > 16.0 && p.y < u_res.y - 16.0)\n"
        "    col = vec3(1.0);\n"
        "  gl_FragColor = vec4(col, 1.0);\n"
        "}\n";

    GLuint v = compile(GL_VERTEX_SHADER, vs);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs);
    prog = glCreateProgram();
    glAttachShader(prog, v);
    glAttachShader(prog, f);
    glBindAttribLocation(prog, 0, "a_pos");
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok)
        die("link");
    a_pos = 0;
    u_res = glGetUniformLocation(prog, "u_res");
    u_hue = glGetUniformLocation(prog, "u_hue");
    u_t = glGetUniformLocation(prog, "u_t");
    u_fps = glGetUniformLocation(prog, "u_fps");
}

static void draw_frame()
{
    double sec = now_sec(&start_t);
    float hue = fmodf((float)(sec * 0.04), 1.f);
    float t = fmodf((float)sec, 2.4f) / 2.4f;

    glViewport(0, 0, width, height);
    glUseProgram(prog);
    glUniform2f(u_res, (float)width, (float)height);
    glUniform1f(u_hue, hue);
    glUniform1f(u_t, t);
    glUniform1f(u_fps, (float)fps_shown);
    static const float quad[] = { -1.f, -1.f, 3.f, -1.f, -1.f, 3.f };
    glVertexAttribPointer(a_pos, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glEnableVertexAttribArray(a_pos);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    frames_in_sec++;
    if (now_sec(&fps_t0) >= 1.0) {
        fps_shown = frames_in_sec;
        fprintf(stderr, "tear-egl: FPS %d  %dx%d\n", fps_shown, width, height);
        frames_in_sec = 0;
        clock_gettime(CLOCK_MONOTONIC, &fps_t0);
    }
}

int main()
{
    fprintf(stderr, "tear-egl: connect\n");
    display = wl_display_connect(NULL);
    if (!display)
        die("wl_display_connect");

    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);
    if (!compositor || !wm_base)
        die("globals");

    surface = wl_compositor_create_surface(compositor);
    xdgs = xdg_wm_base_get_xdg_surface(wm_base, surface);
    xdg_surface_add_listener(xdgs, &xdg_listener, NULL);
    toplevel = xdg_surface_get_toplevel(xdgs);
    xdg_toplevel_add_listener(toplevel, &tl_listener, NULL);
    xdg_toplevel_set_title(toplevel, "hypr-tear-egl");
    xdg_toplevel_set_app_id(toplevel, "hypr-tear-egl");
    xdg_toplevel_set_fullscreen(toplevel, NULL);
    wl_surface_commit(surface);
    int spins = 0;
    while (!configured && spins++ < 200 && wl_display_dispatch(display) >= 0) {}
    if (!configured)
        die("configure");
    fprintf(stderr, "tear-egl: configured %dx%d\n", width, height);

    auto getpd = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay dpy = getpd ? getpd(EGL_PLATFORM_WAYLAND_KHR, display, NULL)
                           : eglGetDisplay((EGLNativeDisplayType)display);
    if (dpy == EGL_NO_DISPLAY)
        die("egl display");
    EGLint maj = 0, min = 0;
    if (!eglInitialize(dpy, &maj, &min))
        die("eglInitialize");

    EGLConfig cfg = nullptr;
    EGLint n = 0;
    const EGLint cattr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE,
    };
    if (!eglChooseConfig(dpy, cattr, &cfg, 1, &n) || n < 1)
        die("eglChooseConfig");

    egl_win = wl_egl_window_create(surface, width, height);
    EGLSurface es = eglCreateWindowSurface(dpy, cfg, (EGLNativeWindowType)egl_win, NULL);
    if (es == EGL_NO_SURFACE)
        die("eglCreateWindowSurface");
    const EGLint ctxa[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxa);
    if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, es, es, ctx))
        die("eglMakeCurrent");
    eglSwapInterval(dpy, 1);
    fprintf(stderr, "tear-egl: GL %s / %s\n", glGetString(GL_VENDOR), glGetString(GL_RENDERER));

    init_gl();
    clock_gettime(CLOCK_MONOTONIC, &start_t);
    fps_t0 = start_t;

    while (running) {
        if (wl_display_dispatch_pending(display) < 0)
            break;
        if (need_resize && egl_win) {
            wl_egl_window_resize(egl_win, width, height, 0, 0);
            need_resize = 0;
            fprintf(stderr, "tear-egl: resize %dx%d\n", width, height);
        }
        draw_frame();
        if (!eglSwapBuffers(dpy, es)) {
            fprintf(stderr, "tear-egl: swap 0x%x\n", eglGetError());
            break;
        }
    }

    fprintf(stderr, "tear-egl: exit, last FPS %d\n", fps_shown);
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(dpy, es);
    eglDestroyContext(dpy, ctx);
    eglTerminate(dpy);
    wl_egl_window_destroy(egl_win);
    return 0;
}
