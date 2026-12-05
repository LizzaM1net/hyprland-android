/* tear-shm — Wayland wl_shm vsync/tear test, без Qt и без EGL.
 * Тот же рисунок, что tear-egl: диагональный градиент + белая полоса.
 * Если этот клиент чистый, а EGL/Qt рвётся — проблема в GPU-пути.
 * Красная полоса снизу — выход по касанию. */
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"

#define NBUF 3

struct buffer {
    struct wl_buffer *wl;
    uint32_t *pixels;
    int busy;
};

static struct wl_display    *display;
static struct wl_compositor *compositor;
static struct wl_shm        *shm;
static struct xdg_wm_base   *wm_base;
static struct wl_seat       *seat;
static struct wl_touch      *touch;
static struct wl_surface    *surface;
static struct xdg_surface   *xdgs;
static struct xdg_toplevel  *toplevel;
static struct wl_callback   *frame_cb;

static int width = 420, height = 935, stride;
static int configured, running = 1, pool_ok;
static struct buffer bufs[NBUF];
static uint8_t *pool_map;
static int pool_fd = -1;
static size_t pool_size;

static int fps_shown, frames_in_sec;
static struct timespec fps_t0, start_t;

static void die(const char *m)
{
    fprintf(stderr, "tear-shm: FAIL %s (%s)\n", m, strerror(errno));
    exit(1);
}

static double now_sec(const struct timespec *t0)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0->tv_sec) + (t.tv_nsec - t0->tv_nsec) * 1e-9;
}

static void wm_ping(void *d, struct xdg_wm_base *b, uint32_t serial)
{
    (void)d;
    xdg_wm_base_pong(b, serial);
}
static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xdg_configure(void *d, struct xdg_surface *s, uint32_t serial)
{
    (void)d;
    xdg_surface_ack_configure(s, serial);
    configured = 1;
}
static const struct xdg_surface_listener xdg_listener = { xdg_configure };

static void tl_configure(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *st)
{
    (void)d;
    (void)t;
    (void)st;
    if (w > 0 && h > 0) {
        width = w;
        height = h;
    }
}
static void tl_close(void *d, struct xdg_toplevel *t)
{
    (void)d;
    (void)t;
    running = 0;
}
static void tl_bounds(void *d, struct xdg_toplevel *t, int32_t w, int32_t h)
{
    (void)d;
    (void)t;
    (void)w;
    (void)h;
}
static void tl_caps(void *d, struct xdg_toplevel *t, struct wl_array *c)
{
    (void)d;
    (void)t;
    (void)c;
}
static const struct xdg_toplevel_listener tl_listener = { tl_configure, tl_close, tl_bounds, tl_caps };

static int in_exit_btn(int x, int y)
{
    int bx = width / 2, by = height - 52, bw = 90, bh = 28;
    return x >= bx - bw && x <= bx + bw && y >= by - bh && y <= by + bh;
}

static void touch_down(void *d, struct wl_touch *t, uint32_t s, uint32_t time,
                       struct wl_surface *surf, int32_t id, wl_fixed_t x, wl_fixed_t y)
{
    (void)d;
    (void)t;
    (void)s;
    (void)time;
    (void)surf;
    (void)id;
    if (in_exit_btn(wl_fixed_to_int(x), wl_fixed_to_int(y)))
        running = 0;
}
static void touch_up(void *d, struct wl_touch *t, uint32_t s, uint32_t time, int32_t id)
{
    (void)d;
    (void)t;
    (void)s;
    (void)time;
    (void)id;
}
static void touch_motion(void *d, struct wl_touch *t, uint32_t time, int32_t id, wl_fixed_t x, wl_fixed_t y)
{
    (void)d;
    (void)t;
    (void)time;
    (void)id;
    (void)x;
    (void)y;
}
static void touch_frame(void *d, struct wl_touch *t)
{
    (void)d;
    (void)t;
}
static void touch_cancel(void *d, struct wl_touch *t)
{
    (void)d;
    (void)t;
}
static const struct wl_touch_listener touch_listener = {
    touch_down, touch_up, touch_motion, touch_frame, touch_cancel, NULL, NULL,
};

static void seat_caps(void *d, struct wl_seat *s, uint32_t caps)
{
    (void)d;
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) && !touch) {
        touch = wl_seat_get_touch(s);
        wl_touch_add_listener(touch, &touch_listener, NULL);
    }
}
static void seat_name(void *d, struct wl_seat *s, const char *n)
{
    (void)d;
    (void)s;
    (void)n;
}
static const struct wl_seat_listener seat_listener = { seat_caps, seat_name };

static void registry(void *d, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver)
{
    (void)d;
    if (!strcmp(iface, "wl_compositor")) {
        uint32_t v = ver > 4 ? 4 : ver;
        compositor = wl_registry_bind(reg, name, &wl_compositor_interface, v);
    } else if (!strcmp(iface, "wl_shm"))
        shm = wl_registry_bind(reg, name, &wl_shm_interface, 1);
    else if (!strcmp(iface, "xdg_wm_base")) {
        wm_base = wl_registry_bind(reg, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(wm_base, &wm_listener, NULL);
    } else if (!strcmp(iface, "wl_seat") && !seat) {
        uint32_t v = ver > 3 ? 3 : ver;
        seat = wl_registry_bind(reg, name, &wl_seat_interface, v);
        wl_seat_add_listener(seat, &seat_listener, NULL);
    }
}
static const struct wl_registry_listener reg_listener = { registry, NULL };

static void buf_release(void *data, struct wl_buffer *b)
{
    (void)b;
    ((struct buffer *)data)->busy = 0;
}
static const struct wl_buffer_listener buf_listener = { buf_release };

static void frame_done(void *d, struct wl_callback *cb, uint32_t time)
{
    (void)d;
    (void)time;
    wl_callback_destroy(cb);
    if (frame_cb == cb)
        frame_cb = NULL;
}
static const struct wl_callback_listener frame_listener = { frame_done };

static int make_fd(size_t sz)
{
    int fd = memfd_create("tear-shm", MFD_CLOEXEC);
    if (fd < 0) {
        char path[128];
        snprintf(path, sizeof path, "%s/tear-shm-XXXXXX",
                 getenv("XDG_RUNTIME_DIR") ? getenv("XDG_RUNTIME_DIR") : "/tmp");
        fd = mkstemp(path);
        if (fd >= 0)
            unlink(path);
    }
    if (fd < 0)
        return -1;
    if (ftruncate(fd, (off_t)sz) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void destroy_pool(void)
{
    int i;
    for (i = 0; i < NBUF; i++) {
        if (bufs[i].wl)
            wl_buffer_destroy(bufs[i].wl);
        bufs[i].wl = NULL;
        bufs[i].pixels = NULL;
        bufs[i].busy = 0;
    }
    if (pool_map && pool_map != MAP_FAILED)
        munmap(pool_map, pool_size);
    pool_map = NULL;
    if (pool_fd >= 0)
        close(pool_fd);
    pool_fd = -1;
    pool_ok = 0;
}

static void alloc_pool(void)
{
    int i;
    struct wl_shm_pool *pool;
    destroy_pool();
    stride = width * 4;
    pool_size = (size_t)stride * (size_t)height * NBUF;
    pool_fd = make_fd(pool_size);
    if (pool_fd < 0)
        die("memfd");
    pool_map = mmap(NULL, pool_size, PROT_READ | PROT_WRITE, MAP_SHARED, pool_fd, 0);
    if (pool_map == MAP_FAILED)
        die("mmap");
    pool = wl_shm_create_pool(shm, pool_fd, (int32_t)pool_size);
    for (i = 0; i < NBUF; i++) {
        off_t off = (off_t)i * stride * height;
        bufs[i].pixels = (uint32_t *)(pool_map + off);
        bufs[i].wl = wl_shm_pool_create_buffer(pool, (int32_t)off, width, height, stride,
                                               WL_SHM_FORMAT_XRGB8888);
        bufs[i].busy = 0;
        wl_buffer_add_listener(bufs[i].wl, &buf_listener, &bufs[i]);
    }
    wl_shm_pool_destroy(pool);
    pool_ok = 1;
    fprintf(stderr, "tear-shm: pool %dx%d x%d\n", width, height, NBUF);
}

static uint32_t hsl_xrgb(float h, float s, float l)
{
    float c = (1.f - fabsf(2.f * l - 1.f)) * s;
    float hp = h * 6.f;
    float x = c * (1.f - fabsf(fmodf(hp, 2.f) - 1.f));
    float r = 0, g = 0, b = 0, m = l - 0.5f * c;
    if (hp < 1) {
        r = c;
        g = x;
    } else if (hp < 2) {
        r = x;
        g = c;
    } else if (hp < 3) {
        g = c;
        b = x;
    } else if (hp < 4) {
        g = x;
        b = c;
    } else if (hp < 5) {
        r = x;
        b = c;
    } else {
        r = c;
        b = x;
    }
    int R = (int)((r + m) * 255.f + 0.5f);
    int G = (int)((g + m) * 255.f + 0.5f);
    int B = (int)((b + m) * 255.f + 0.5f);
    if (R < 0)
        R = 0;
    if (R > 255)
        R = 255;
    if (G < 0)
        G = 0;
    if (G > 255)
        G = 255;
    if (B < 0)
        B = 0;
    if (B > 255)
        B = 255;
    return 0xff000000u | ((uint32_t)R << 16) | ((uint32_t)G << 8) | (uint32_t)B;
}

static void paint(struct buffer *b)
{
    double sec = now_sec(&start_t);
    float hue = fmodf((float)(sec * 0.04), 1.f);
    float t = fmodf((float)sec, 2.4f) / 2.4f;
    float span = (float)(width + height);
    float k = t * span;
    uint32_t c0 = hsl_xrgb(hue, 0.85f, 0.55f);
    uint32_t c1 = hsl_xrgb(fmodf(hue + 0.33f, 1.f), 0.9f, 0.45f);
    uint32_t c2 = hsl_xrgb(fmodf(hue + 0.66f, 1.f), 0.85f, 0.35f);
    int x, y;
    int bx0 = width / 2 - 90, bx1 = width / 2 + 90, by0 = height - 78, by1 = height - 26;
    float bar = (fps_shown / 120.f);
    if (bar > 1.f)
        bar = 1.f;
    int barw = 16 + (int)(bar * 180.f);

    for (y = 0; y < height; y++) {
        uint32_t *row = b->pixels + y * width;
        for (x = 0; x < width; x++) {
            float along = (x + y) / span;
            uint32_t col;
            float m = along * 2.f;
            if (m < 1.f) {
                int r0 = (c0 >> 16) & 255, g0 = (c0 >> 8) & 255, b0 = c0 & 255;
                int r1 = (c1 >> 16) & 255, g1 = (c1 >> 8) & 255, b1 = c1 & 255;
                int R = (int)(r0 + (r1 - r0) * m);
                int G = (int)(g0 + (g1 - g0) * m);
                int B = (int)(b0 + (b1 - b0) * m);
                col = 0xff000000u | ((uint32_t)R << 16) | ((uint32_t)G << 8) | (uint32_t)B;
            } else {
                m -= 1.f;
                int r0 = (c1 >> 16) & 255, g0 = (c1 >> 8) & 255, b0 = c1 & 255;
                int r1 = (c2 >> 16) & 255, g1 = (c2 >> 8) & 255, b1 = c2 & 255;
                int R = (int)(r0 + (r1 - r0) * m);
                int G = (int)(g0 + (g1 - g0) * m);
                int B = (int)(b0 + (b1 - b0) * m);
                col = 0xff000000u | ((uint32_t)R << 16) | ((uint32_t)G << 8) | (uint32_t)B;
            }
            if (fabsf((float)(x + y) - k) < 5.f)
                col = 0xffffffffu;
            if (x >= bx0 && x < bx1 && y >= by0 && y < by1)
                col = 0xffc62828u;
            if (y < 20 && x >= 16 && x < barw)
                col = 0xffffffffu;
            row[x] = col;
        }
    }

    frames_in_sec++;
    if (now_sec(&fps_t0) >= 1.0) {
        fps_shown = frames_in_sec;
        fprintf(stderr, "tear-shm: FPS %d  %dx%d\n", fps_shown, width, height);
        frames_in_sec = 0;
        clock_gettime(CLOCK_MONOTONIC, &fps_t0);
    }
}

static struct buffer *next_buf(void)
{
    int i;
    for (i = 0; i < NBUF; i++)
        if (!bufs[i].busy)
            return &bufs[i];
    return NULL;
}

int main(void)
{
    fprintf(stderr, "tear-shm: connect\n");
    display = wl_display_connect(NULL);
    if (!display)
        die("connect");

    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);
    if (!compositor || !wm_base || !shm)
        die("globals");

    surface = wl_compositor_create_surface(compositor);
    xdgs = xdg_wm_base_get_xdg_surface(wm_base, surface);
    xdg_surface_add_listener(xdgs, &xdg_listener, NULL);
    toplevel = xdg_surface_get_toplevel(xdgs);
    xdg_toplevel_add_listener(toplevel, &tl_listener, NULL);
    xdg_toplevel_set_title(toplevel, "hypr-tear-shm");
    xdg_toplevel_set_app_id(toplevel, "hypr-tear-shm");
    xdg_toplevel_set_fullscreen(toplevel, NULL);
    wl_surface_commit(surface);
    int spins = 0;
    while (!configured && spins++ < 200 && wl_display_dispatch(display) >= 0) {}
    if (!configured)
        die("configure");

    alloc_pool();
    clock_gettime(CLOCK_MONOTONIC, &start_t);
    fps_t0 = start_t;

    while (running) {
        struct buffer *b;
        while (!(b = next_buf())) {
            if (wl_display_dispatch(display) < 0) {
                running = 0;
                break;
            }
        }
        if (!running)
            break;
        paint(b);
        b->busy = 1;
        wl_surface_attach(surface, b->wl, 0, 0);
        if (wl_surface_get_version(surface) >= 4)
            wl_surface_damage_buffer(surface, 0, 0, INT32_MAX, INT32_MAX);
        else
            wl_surface_damage(surface, 0, 0, INT32_MAX, INT32_MAX);
        if (frame_cb)
            wl_callback_destroy(frame_cb);
        frame_cb = wl_surface_frame(surface);
        wl_callback_add_listener(frame_cb, &frame_listener, NULL);
        wl_surface_commit(surface);
        while (frame_cb && running) {
            if (wl_display_dispatch(display) < 0) {
                running = 0;
                break;
            }
        }
    }

    fprintf(stderr, "tear-shm: exit, last FPS %d\n", fps_shown);
    destroy_pool();
    return 0;
}
