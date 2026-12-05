#include "waylandwm.h"

#include <QOffscreenSurface>
#include <QtGui/qopenglcontext_platform.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <climits>

// ---- константы без libdrm ----
static constexpr uint32_t FMT_ABGR8888 = 0x34324241; // fourcc A,B,2,4 — байты в памяти R,G,B,A
static constexpr uint32_t BTN_LEFT     = 0x110;
static constexpr uint32_t BTN_RIGHT    = 0x111;
static constexpr uint32_t BTN_MIDDLE   = 0x112;

// AHardwareBuffer_getNativeHandle — VNDK-функция, в NDK нет: достаём из libnativewindow (как в аллокаторе aquamarine).
struct NativeHandleLayout {
    int version;
    int numFds;
    int numInts;
    int data[0];
};

using TGetNativeHandle = const NativeHandleLayout* (*)(AHardwareBuffer*);
static TGetNativeHandle ahbNativeHandleFn = nullptr;

static const NativeHandleLayout* ahbNativeHandle(AHardwareBuffer* ahb) {
    if (!ahbNativeHandleFn) {
        if (void* lib = dlopen("libnativewindow.so", RTLD_NOW | RTLD_LOCAL))
            ahbNativeHandleFn = reinterpret_cast<TGetNativeHandle>(dlsym(lib, "AHardwareBuffer_getNativeHandle"));
    }
    return ahbNativeHandleFn ? ahbNativeHandleFn(ahb) : nullptr;
}

// Точки входа расширений EGL/GL (NDK-заголовки прототипов не дают) — через eglGetProcAddress.
using TImageTargetTexture2D = void (*)(GLenum, EGLImageKHR);
using TCreateImageKHR       = EGLImageKHR(EGLAPIENTRY*)(EGLDisplay, EGLContext, EGLenum, EGLClientBuffer, const EGLint*);
using TDestroyImageKHR      = EGLBoolean(EGLAPIENTRY*)(EGLDisplay, EGLImageKHR);
static TImageTargetTexture2D imageTargetTexture2DFn = nullptr;
static TCreateImageKHR       createImageFn          = nullptr;
static TDestroyImageKHR      destroyImageFn         = nullptr;

static wl_buffer* dmabufBufferFor(zwp_linux_dmabuf_v1* dmabuf, int fd, uint32_t stride, int w, int h) {
    wl_buffer* buffer = nullptr;
    if (auto* params = zwp_linux_dmabuf_v1_create_params(dmabuf)) {
        zwp_linux_buffer_params_v1_add(params, fd, 0, 0, static_cast<int32_t>(stride), 0, 0); // модификатор LINEAR = 0
        buffer = zwp_linux_buffer_params_v1_create_immed(params, w, h, FMT_ABGR8888, 0);
        zwp_linux_buffer_params_v1_destroy(params);
    }
    return buffer;
}

// Композитор обязан прислать frame callback после показа кадра, но на практике шлёт его не на каждом
// кадре (Hyprland: только на кадре без damage либо когда у монитора нет запрошенного кадра), и клиент,
// ждущий callback, может повиснуть до постороннего события. Стандартная клиентская защита (как в
// Chromium): не дольше двух vblank — иначе считаем кадр показанным и идём дальше.
static constexpr int FRAME_CALLBACK_TIMEOUT_MS = 24;

WaylandWm::WaylandWm(QObject* parent) : QObject(parent) {
    m_frameListener.done  = frameDone;
    m_wmBaseListener.ping = wmBasePing;

    m_frameTimer.setSingleShot(true);
    connect(&m_frameTimer, &QTimer::timeout, this, [this] {
        if (!m_framePending)
            return;
        if (qEnvironmentVariableIsSet("HYPR_MENU_DEBUG"))
            qInfo("waylandwm: frame callback timeout — считаем кадр показанным");
        onFrameDone();
    });
}

WaylandWm::~WaylandWm() {
    if (m_glContext)
        m_glContext->makeCurrent(m_offscreen);
    for (auto& b : m_pool)
        destroyBuffer(b.get());
    m_pool.clear();
    for (auto& b : m_retired)
        destroyBuffer(b.get());
    m_retired.clear();
    m_attached = nullptr;

    if (m_pointer) wl_pointer_release(m_pointer);
    if (m_seat) wl_seat_release(m_seat);
    if (m_toplevel) xdg_toplevel_destroy(m_toplevel);
    if (m_xdgSurface) xdg_surface_destroy(m_xdgSurface);
    if (m_surface) wl_surface_destroy(m_surface);
    if (m_xdgWmBase) xdg_wm_base_destroy(m_xdgWmBase);
    if (m_dmabuf) zwp_linux_dmabuf_v1_destroy(m_dmabuf);
    if (m_viewport) wp_viewport_destroy(m_viewport);
    if (m_viewporter) wp_viewporter_destroy(m_viewporter);
    if (m_fractional) wp_fractional_scale_v1_destroy(m_fractional);
    if (m_fractionalMgr) wp_fractional_scale_manager_v1_destroy(m_fractionalMgr);
    if (m_compositor) wl_compositor_destroy(m_compositor);
    if (m_registry) wl_registry_destroy(m_registry);
    if (m_display) wl_display_disconnect(m_display);
}

bool WaylandWm::start(const QString& appId, QOpenGLContext* glContext, QOffscreenSurface* offscreen) {
    m_glContext     = glContext;
    m_offscreen     = offscreen;
    auto* eglNative = glContext ? glContext->nativeInterface<QNativeInterface::QEGLContext>() : nullptr;
    m_eglDisplay    = eglNative ? eglNative->display() : EGL_NO_DISPLAY;
    if (!imageTargetTexture2DFn)
        imageTargetTexture2DFn = reinterpret_cast<TImageTargetTexture2D>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    if (!createImageFn)
        createImageFn = reinterpret_cast<TCreateImageKHR>(eglGetProcAddress("eglCreateImageKHR"));
    if (!destroyImageFn)
        destroyImageFn = reinterpret_cast<TDestroyImageKHR>(eglGetProcAddress("eglDestroyImageKHR"));

    if (m_eglDisplay == EGL_NO_DISPLAY || !imageTargetTexture2DFn || !createImageFn || !destroyImageFn) {
        qWarning("waylandwm: no EGL display or image extension entry points — GPU path unavailable");
        return false;
    }

    const QByteArray name = qgetenv("WAYLAND_DISPLAY");
    m_display = wl_display_connect(name.isEmpty() ? nullptr : name.constData());
    if (!m_display) {
        qWarning("waylandwm: wl_display_connect failed (WAYLAND_DISPLAY=%s)", name.constData());
        return false;
    }

    if (!setupRegistry())
        return false;
    if (!setupSurface())
        return false;

    // дробный масштаб монитора (3.2): буфер = logical * scale, а логический размер поверхности
    // задаётся viewport'ом. Без этого буфер трактуется как logical-пиксели и растягивается ×scale.
    if (m_fractionalMgr) {
        m_fractional                     = wp_fractional_scale_manager_v1_get_fractional_scale(m_fractionalMgr, m_surface);
        m_fractionalListener.preferred_scale = preferredScale;
        wp_fractional_scale_v1_add_listener(m_fractional, &m_fractionalListener, this);
        wl_display_roundtrip(m_display); // preferred_scale приходит сразу — нужен до создания пула
    }
    if (m_viewporter)
        m_viewport = wp_viewporter_get_viewport(m_viewporter, m_surface);

    // первый commit без буфера: композитор отвечает configure'ом
    wl_surface_commit(m_surface);
    if (!waitConfigure())
        return false;

    xdg_surface_ack_configure(m_xdgSurface, m_lastSerial);

    // затайловому окну Hyprland присылает размер; 0 — выбираем сами (floating)
    if (m_logicalSize.isEmpty()) {
        m_logicalSize = QSize(420, 935);
        xdg_surface_set_window_geometry(m_xdgSurface, 0, 0, m_logicalSize.width(), m_logicalSize.height());
        wl_surface_commit(m_surface);
    }

    if (m_viewport)
        wp_viewport_set_destination(m_viewport, m_logicalSize.width(), m_logicalSize.height());

    if (!createPool(bufferSizeFor(m_logicalSize))) {
        qWarning("waylandwm: buffer pool creation failed");
        return false;
    }

    // wayland fd → цикл событий Qt
    m_notifier = new QSocketNotifier(wl_display_get_fd(m_display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this](QSocketDescriptor, QSocketNotifier::Type) {
        dispatch();
        flush();
    });

    flush();
    qInfo("waylandwm: ready, logical %dx%d, scale %.2f, buffer %dx%d, %d buffers", m_logicalSize.width(), m_logicalSize.height(), m_scale, m_bufferSize.width(),
          m_bufferSize.height(), int(m_pool.size()));
    Q_UNUSED(appId);
    emit configured();
    return true;
}

bool WaylandWm::setupRegistry() {
    m_registryListener.global        = registryGlobal;
    m_registryListener.global_remove = registryRemove;
    m_registry = wl_display_get_registry(m_display);
    wl_registry_add_listener(m_registry, &m_registryListener, this);
    if (wl_display_roundtrip(m_display) < 0)
        return false;

    if (!m_compositor || !m_seat || !m_xdgWmBase || !m_dmabuf) {
        qWarning("waylandwm: missing globals (compositor=%p seat=%p xdg=%p dmabuf=%p)", (void*)m_compositor, (void*)m_seat, (void*)m_xdgWmBase, (void*)m_dmabuf);
        return false;
    }
    return true;
}

bool WaylandWm::setupSurface() {
    m_surface = wl_compositor_create_surface(m_compositor);
    if (!m_surface)
        return false;

    m_xdgSurface                   = xdg_wm_base_get_xdg_surface(m_xdgWmBase, m_surface);
    m_xdgSurfaceListener.configure = xdgSurfaceConfigure;
    xdg_surface_add_listener(m_xdgSurface, &m_xdgSurfaceListener, this);

    m_toplevel                    = xdg_surface_get_toplevel(m_xdgSurface);
    m_toplevelListener.configure  = toplevelConfigure;
    m_toplevelListener.close      = toplevelClose;
    xdg_toplevel_add_listener(m_toplevel, &m_toplevelListener, this);
    xdg_toplevel_set_app_id(m_toplevel, "hypr-menu");

    return true;
}

bool WaylandWm::waitConfigure() {
    while (!m_configured) {
        if (wl_display_dispatch(m_display) < 0) {
            qWarning("waylandwm: dispatch failed while waiting configure");
            return false;
        }
    }
    return true;
}

bool WaylandWm::createPool(QSize px) {
    const int w = px.width();
    const int h = px.height();
    if (w < 1 || h < 1 || w > 8192 || h > 8192)
        return false;

    if (!m_glContext->makeCurrent(m_offscreen)) {
        qWarning("waylandwm: makeCurrent failed");
        return false;
    }

    for (int i = 0; i < 2; ++i) {
        auto buf = std::make_unique<WaylandGpuBuffer>();
        buf->wm  = this;

        AHardwareBuffer_Desc desc = {};
        desc.width  = static_cast<uint32_t>(w);
        desc.height = static_cast<uint32_t>(h);
        desc.layers = 1;
        desc.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
        // GPU_COLOR_OUTPUT — рисуем мы; GPU_SAMPLED_IMAGE — сэмплирует композитор;
        // CPU_READ_OFTEN — гарантия LINEAR (та же комбинация, что в аллокаторе aquamarine).
        desc.usage  = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;

        if (AHardwareBuffer_allocate(&desc, &buf->ahb) != 0 || !buf->ahb) {
            qWarning("waylandwm: AHardwareBuffer_allocate(%dx%d) failed", w, h);
            return false;
        }

        AHardwareBuffer_Desc real = {};
        AHardwareBuffer_describe(buf->ahb, &real);
        buf->stride = real.stride * 4;

        if (const auto* handle = ahbNativeHandle(buf->ahb); handle && handle->numFds >= 1)
            buf->dmaFd = handle->data[0];
        if (buf->dmaFd < 0) {
            qWarning("waylandwm: buffer has no dma fd");
            return false;
        }

        const EGLint attribs[] = {
            EGL_WIDTH,                     w,
            EGL_HEIGHT,                    h,
            EGL_LINUX_DRM_FOURCC_EXT,      static_cast<EGLint>(FMT_ABGR8888),
            EGL_DMA_BUF_PLANE0_FD_EXT,     buf->dmaFd,
            EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
            EGL_DMA_BUF_PLANE0_PITCH_EXT,  static_cast<EGLint>(buf->stride),
            EGL_NONE,
        };
        buf->image = createImageFn(m_eglDisplay, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, attribs);
        if (buf->image == EGL_NO_IMAGE_KHR) {
            qWarning("waylandwm: eglCreateImageKHR failed: 0x%x", eglGetError());
            return false;
        }

        glGenTextures(1, &buf->texture);
        glBindTexture(GL_TEXTURE_2D, buf->texture);
        imageTargetTexture2DFn(GL_TEXTURE_2D, buf->image);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        buf->buffer = dmabufBufferFor(m_dmabuf, buf->dmaFd, buf->stride, w, h);
        if (!buf->buffer) {
            qWarning("waylandwm: dmabuf wl_buffer creation failed");
            return false;
        }
        buf->listener.release = bufferRelease;
        wl_buffer_add_listener(buf->buffer, &buf->listener, buf.get());

        m_pool.push_back(std::move(buf));
    }

    m_bufferSize = px;
    return true;
}

QSize WaylandWm::bufferSizeFor(QSize logical) const {
    return QSize(qCeil(logical.width() * m_scale), qCeil(logical.height() * m_scale));
}

void WaylandWm::destroyBuffer(WaylandGpuBuffer* b) {
    if (b->buffer) wl_buffer_destroy(b->buffer);
    if (b->texture) glDeleteTextures(1, &b->texture);
    if (b->image != EGL_NO_IMAGE_KHR) destroyImageFn(m_eglDisplay, b->image);
    // dmaFd принадлежит AHardwareBuffer — не закрываем
    if (b->ahb) AHardwareBuffer_release(b->ahb);
}

bool WaylandWm::resize(QSize logical) {
    if (logical.isEmpty())
        return false;
    if (logical == m_logicalSize && bufferSizeFor(logical) == m_bufferSize)
        return true; // уже так

    if (!m_glContext->makeCurrent(m_offscreen))
        return false;

    // старые буферы не уничтожаем, пока композитор не перешёл на новый размер; текущий остаётся
    // m_attached до первой замены (destroy буфера под композитором — protocol error)
    for (auto& b : m_pool) {
        b->state = WaylandGpuBuffer::State::Retired;
        m_retired.push_back(std::move(b));
    }
    m_pool.clear();

    m_logicalSize = logical;
    if (m_viewport)
        wp_viewport_set_destination(m_viewport, logical.width(), logical.height());
    xdg_surface_set_window_geometry(m_xdgSurface, 0, 0, logical.width(), logical.height());
    return createPool(bufferSizeFor(logical));
}

WaylandGpuBuffer* WaylandWm::acquireBuffer() {
    for (auto& b : m_pool) {
        if (b->state != WaylandGpuBuffer::State::Free)
            continue;
        b->state = WaylandGpuBuffer::State::Rendering;
        return b.get();
    }
    return nullptr;
}

void WaylandWm::discardBuffer(WaylandGpuBuffer* buf) {
    if (buf)
        buf->state = WaylandGpuBuffer::State::Free;
}

void WaylandWm::submitBuffer(WaylandGpuBuffer* buf) {
    // Явной синхронизации в linux-dmabuf v3 нет, а Hyprland на этом бэкенде не поддерживает
    // wp_linux_drm_syncobj_v1 (нет drm syncobj) — кадр должен быть реально готов ДО commit'а.
    glFinish();

    // frame callback в том же commit, что и буфер: следующий кадр — не раньше показа этого
    if (auto* cb = wl_surface_frame(m_surface))
        wl_callback_add_listener(cb, &m_frameListener, this);
    wl_surface_attach(m_surface, buf->buffer, 0, 0);
    wl_surface_damage_buffer(m_surface, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(m_surface);
    flush();

    WaylandGpuBuffer* prev = m_attached;
    buf->state     = WaylandGpuBuffer::State::Attached;
    buf->released  = false;
    m_attached     = buf;
    m_framePending = true;
    m_frameTimer.start(FRAME_CALLBACK_TIMEOUT_MS);

    // композитор мог прислать release прежнего буфера раньше, чем тот перестал быть текущим
    if (prev && prev != buf && prev->released)
        onBufferRelease(prev);
}

void WaylandWm::dispatch() {
    // Каноничный паттерн libwayland: пока очередь не пуста — обрабатываем; затем читаем сокет.
    // Вызывается только из QSocketNotifier (сокет читаем), read_events не заблокирует надолго.
    while (wl_display_prepare_read(m_display) != 0)
        wl_display_dispatch_pending(m_display);
    flush();
    if (wl_display_read_events(m_display) < 0) {
        qWarning("waylandwm: read_events failed: %s", strerror(errno));
        if (m_notifier)
            m_notifier->setEnabled(false); // не крутимся на ошибке
        return;
    }
    wl_display_dispatch_pending(m_display);
}

void WaylandWm::flush() {
    wl_display_flush(m_display);
}

// ---- listeners -----------------------------------------------------------

void WaylandWm::registryGlobal(void* data, wl_registry* reg, uint32_t name, const char* iface, uint32_t version) {
    auto* self = static_cast<WaylandWm*>(data);
    if (strcmp(iface, wl_compositor_interface.name) == 0) {
        self->m_compositor = static_cast<wl_compositor*>(wl_registry_bind(reg, name, &wl_compositor_interface, std::min(version, 5u)));
    } else if (strcmp(iface, wl_seat_interface.name) == 0) {
        self->m_seat                = static_cast<wl_seat*>(wl_registry_bind(reg, name, &wl_seat_interface, std::min(version, 7u)));
        self->m_seatListener.capabilities = seatCaps;
        self->m_seatListener.name         = seatName;
        wl_seat_add_listener(self->m_seat, &self->m_seatListener, self);
    } else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
        self->m_xdgWmBase = static_cast<xdg_wm_base*>(wl_registry_bind(reg, name, &xdg_wm_base_interface, std::min(version, 2u)));
        xdg_wm_base_add_listener(self->m_xdgWmBase, &self->m_wmBaseListener, self);
    } else if (strcmp(iface, zwp_linux_dmabuf_v1_interface.name) == 0) {
        // v3: формат/модификаторы приходят событиями (таблица фидбека нужна только v4+)
        self->m_dmabuf = static_cast<zwp_linux_dmabuf_v1*>(wl_registry_bind(reg, name, &zwp_linux_dmabuf_v1_interface, std::min(version, 3u)));
    } else if (strcmp(iface, wp_viewporter_interface.name) == 0) {
        self->m_viewporter = static_cast<wp_viewporter*>(wl_registry_bind(reg, name, &wp_viewporter_interface, 1));
    } else if (strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0) {
        self->m_fractionalMgr = static_cast<wp_fractional_scale_manager_v1*>(wl_registry_bind(reg, name, &wp_fractional_scale_manager_v1_interface, 1));
    }
}

void WaylandWm::registryRemove(void*, wl_registry*, uint32_t) {
    ;
}

void WaylandWm::seatCaps(void* data, wl_seat*, uint32_t caps) {
    auto* self = static_cast<WaylandWm*>(data);
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !self->m_pointer) {
        self->m_pointer                = wl_seat_get_pointer(self->m_seat);
        self->m_pointerListener.enter  = pointerEnter;
        self->m_pointerListener.leave  = pointerLeave;
        self->m_pointerListener.motion = pointerMotion;
        self->m_pointerListener.button = pointerButton;
        self->m_pointerListener.axis   = pointerAxis;
        self->m_pointerListener.frame  = pointerFrame;
        wl_pointer_add_listener(self->m_pointer, &self->m_pointerListener, self);
    }
}

void WaylandWm::seatName(void*, wl_seat*, const char*) {
    ;
}

void WaylandWm::wmBasePing(void*, xdg_wm_base* base, uint32_t serial) {
    xdg_wm_base_pong(base, serial);
}

void WaylandWm::preferredScale(void* data, wp_fractional_scale_v1*, uint32_t scale) {
    if (qEnvironmentVariableIsSet("HYPR_MENU_DEBUG"))
        qInfo("waylandwm: preferred_scale %u", scale);
    auto* self       = static_cast<WaylandWm*>(data);
    self->m_scale    = scale / 120.0;
    const auto px    = self->bufferSizeFor(self->m_logicalSize);
    if (self->m_configured && px != self->m_bufferSize) // масштаб монитора сменился при жизни окна
        emit self->resized(self->m_logicalSize);
}

void WaylandWm::bufferRelease(void* data, wl_buffer*) {
    auto* buf = static_cast<WaylandGpuBuffer*>(data);
    if (buf && buf->wm)
        buf->wm->onBufferRelease(buf);
}

void WaylandWm::onBufferRelease(WaylandGpuBuffer* b) {
    b->released = true;
    if (b == m_attached)
        return; // всё ещё текущий буфер поверхности: применится после замены (submitBuffer)
    if (b->state == WaylandGpuBuffer::State::Retired) {
        // композитор выпустил буфер старого размера — уничтожаем здесь и только здесь: у прокси,
        // для которого в очереди ещё есть события, листенер обнуляется и libwayland делает wl_abort
        // на dispatch («listener function … is NULL»)
        m_retired.erase(std::remove_if(m_retired.begin(), m_retired.end(), [b](const auto& p) { return p.get() == b; }), m_retired.end());
        return;
    }
    b->state = WaylandGpuBuffer::State::Free;
    emit ready();
}

void WaylandWm::onFrameDone() {
    m_framePending = false;
    m_frameTimer.stop();

    // композитор показал кадр с m_attached: прочие приаттаченные ему больше не нужны
    // (страховка для композитора, который не шлёт release). Буферы старого размера не трогаем —
    // они уничтожаются по своему release.
    for (auto& b : m_pool)
        if (b->state == WaylandGpuBuffer::State::Attached && b.get() != m_attached)
            b->state = WaylandGpuBuffer::State::Free;

    emit ready();
}

void WaylandWm::pointerEnter(void* data, wl_pointer*, uint32_t, wl_surface*, wl_fixed_t sx, wl_fixed_t sy) {
    auto* self = static_cast<WaylandWm*>(data);
    self->m_pointerPos = QPointF(wl_fixed_to_double(sx), wl_fixed_to_double(sy));
    emit self->pointerMoved(self->m_pointerPos, self->m_pointerButtons);
}

void WaylandWm::pointerLeave(void* data, wl_pointer*, uint32_t, wl_surface*) {
    static_cast<WaylandWm*>(data)->m_pointerButtons = Qt::NoButton;
}

void WaylandWm::pointerMotion(void* data, wl_pointer*, uint32_t, wl_fixed_t sx, wl_fixed_t sy) {
    auto* self = static_cast<WaylandWm*>(data);
    self->m_pointerPos = QPointF(wl_fixed_to_double(sx), wl_fixed_to_double(sy));
    emit self->pointerMoved(self->m_pointerPos, self->m_pointerButtons);
}

void WaylandWm::pointerButton(void* data, wl_pointer*, uint32_t, uint32_t, uint32_t button, uint32_t state) {
    auto* self         = static_cast<WaylandWm*>(data);
    const int  btn     = button == BTN_LEFT ? 0 : button == BTN_MIDDLE ? 1 : 2;
    const bool pressed = state == WL_POINTER_BUTTON_STATE_PRESSED;
    const auto mask    = btn == 0 ? Qt::LeftButton : btn == 1 ? Qt::MiddleButton : Qt::RightButton;
    if (pressed)
        self->m_pointerButtons |= mask;
    else
        self->m_pointerButtons &= ~mask;
    emit self->pointerClicked(btn, pressed, self->m_pointerPos, self->m_pointerButtons);
}

void WaylandWm::pointerAxis(void*, wl_pointer*, uint32_t, uint32_t, wl_fixed_t) {
    ;
}

void WaylandWm::pointerFrame(void*, wl_pointer*) {
    ;
}

void WaylandWm::xdgSurfaceConfigure(void* data, xdg_surface*, uint32_t serial) {
    auto* self = static_cast<WaylandWm*>(data);
    self->m_lastSerial = serial;

    if (!self->m_configured) {
        self->m_configured = true; // первый configure: его ждёт блокирующий start()
        return;
    }

    // последующие раунды: ack сразу; размер применит приложение по сигналу resized
    xdg_surface_ack_configure(self->m_xdgSurface, serial);
    if (self->m_pendingLogical && *self->m_pendingLogical != self->m_logicalSize) {
        const QSize size = *self->m_pendingLogical;
        self->m_pendingLogical.reset();
        emit self->resized(size);
    }
}

void WaylandWm::toplevelConfigure(void* data, xdg_toplevel*, int32_t w, int32_t h, wl_array*) {
    auto* self = static_cast<WaylandWm*>(data);
    if (w > 0 && h > 0)
        self->m_pendingLogical = QSize(w, h);
}

void WaylandWm::toplevelClose(void* data, xdg_toplevel*) {
    emit static_cast<WaylandWm*>(data)->closed();
}

void WaylandWm::frameDone(void* data, wl_callback* cb, uint32_t) {
    wl_callback_destroy(cb);
    static_cast<WaylandWm*>(data)->onFrameDone();
}

#include "moc_waylandwm.cpp"
