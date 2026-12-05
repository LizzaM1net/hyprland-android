// hypr-menu: wayland-клиент + GPU-буферы для QQuickRenderControl.
//
// Как кадр попадает на экран (без единой копии):
//   Quick (RHI/OpenGL) рисует сцену прямо в текстуру, которая является EGLImage-обёрткой
//   AHardwareBuffer'а (графическая память, выделенная gralloc) → тот же буфер уходит композитору
//   как wl_buffer (zwp_linux_dmabuf_v1: fd dma-buf + формат + stride) → Hyprland сэмплирует его
//   как текстуру и компонует со всем остальным (то, что на Android делает SurfaceFlinger).
//
// EGL: системный libEGL PowerVR через EGL_DEFAULT_DISPLAY. Wayland-платформы у этого EGL нет
// (только EGL_KHR_platform_android), поэтому буферы в wayland передаём сами, а не через wl_egl_window.
//
// Синхронизация буферов — по протоколу:
//   • буфер можно рисовать, только когда композитор прислал wl_buffer.release (или заменил его
//     следующим кадром); • новый кадр коммитится не чаще одного на frame callback.
#pragma once

#include <QObject>
#include <QPointer>
#include <QSize>
#include <QPointF>
#include <QSocketNotifier>
#include <QTimer>

#include <memory>
#include <optional>
#include <tuple>
#include <vector>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include "linux-dmabuf-unstable-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include <android/hardware_buffer.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

class QOpenGLContext;
class QOffscreenSurface;
class WaylandWm;

// Один GPU-буфер: AHardwareBuffer (LINEAR) → dma-buf fd → EGLImage → текстура → wl_buffer.
struct WaylandGpuBuffer {
    enum class State {
        Free,     // можно рисовать
        Rendering,// взят приложением
        Attached, // приаттачен к wl_surface; нельзя трогать до release/замены
        Retired,  // старого размера, ждёт замены в surface, потом уничтожается
    };

    AHardwareBuffer*    ahb      = nullptr;
    uint32_t            stride   = 0; // байт на строку
    int                 dmaFd    = -1; // из native handle; владеет AHardwareBuffer
    EGLImageKHR         image    = EGL_NO_IMAGE_KHR;
    GLuint              texture  = 0;
    wl_buffer*          buffer   = nullptr;
    wl_buffer_listener  listener = {};
    WaylandWm*          wm       = nullptr;
    State               state    = State::Free;
    bool                released = false;   // композитор прислал wl_buffer.release
};

class WaylandWm : public QObject {
    Q_OBJECT
public:
    explicit WaylandWm(QObject* parent = nullptr);
    ~WaylandWm() override;

    // Подключение: display → registry → surface/xdg → configure (блокирующе) → пул буферов.
    bool start(const QString& appId, QOpenGLContext* glContext, QOffscreenSurface* offscreen);

    QSize logicalSize() const { return m_logicalSize; }   // координаты wayland (configure, ввод)
    double scale() const { return m_scale; }              // preferred_scale монитора (wp_fractional_scale)
    QSize bufferSize() const { return m_bufferSize; }     // физические пиксели = ceil(logical * scale)
    bool  resize(QSize logical);      // пересоздать пул под новый размер
    bool  framePending() const { return m_framePending; } // кадр в полёте: ждём frame callback

    WaylandGpuBuffer* acquireBuffer();            // Free → Rendering; nullptr — свободных нет
    void              submitBuffer(WaylandGpuBuffer*); // glFinish + attach + commit
    void              discardBuffer(WaylandGpuBuffer*); // рисовать не пришлось → Free

signals:
    void configured();                           // первый configure ack'нут, пул создан
    void resized(QSize logical);                 // композитор сменил размер
    void ready();                                // можно пробовать следующий кадр (frame callback / release)
    void pointerMoved(QPointF pos, Qt::MouseButtons buttons);
    void pointerClicked(int button, bool pressed, QPointF pos, Qt::MouseButtons buttons); // button: 0=L,1=M,2=R
    void closed();

private:
    // wayland
    wl_display*                m_display         = nullptr;
    wl_registry*               m_registry        = nullptr;
    wl_compositor*             m_compositor      = nullptr;
    wl_seat*                   m_seat            = nullptr;
    wl_pointer*                m_pointer         = nullptr;
    xdg_wm_base*               m_xdgWmBase       = nullptr;
    zwp_linux_dmabuf_v1*       m_dmabuf          = nullptr;
    wp_viewporter*             m_viewporter      = nullptr;
    wp_viewport*               m_viewport        = nullptr;
    wp_fractional_scale_manager_v1* m_fractionalMgr = nullptr;
    wp_fractional_scale_v1*    m_fractional      = nullptr;
    wl_surface*                m_surface         = nullptr;
    xdg_surface*               m_xdgSurface      = nullptr;
    xdg_toplevel*              m_toplevel        = nullptr;

    wl_registry_listener       m_registryListener     = {};
    wl_seat_listener           m_seatListener         = {};
    wl_pointer_listener        m_pointerListener      = {};
    xdg_wm_base_listener       m_wmBaseListener       = {};
    xdg_surface_listener       m_xdgSurfaceListener   = {};
    xdg_toplevel_listener      m_toplevelListener     = {};
    wl_callback_listener       m_frameListener        = {};
    wp_fractional_scale_v1_listener m_fractionalListener = {};

    // Qt/GL
    QPointer<QOpenGLContext>   m_glContext;
    QOffscreenSurface*         m_offscreen      = nullptr;
    EGLDisplay                 m_eglDisplay     = EGL_NO_DISPLAY;
    QSocketNotifier*           m_notifier       = nullptr;
    QTimer                     m_frameTimer;      // страховка: композитор может не прислать frame callback

    // буферы
    std::vector<std::unique_ptr<WaylandGpuBuffer>> m_pool;
    std::vector<std::unique_ptr<WaylandGpuBuffer>> m_retired; // старого размера: живут, пока композитор не перешёл на новый
    WaylandGpuBuffer*          m_attached       = nullptr;    // текущий буфер поверхности
    bool                       m_framePending   = false;
    double                     m_scale          = 1.0;
    QSize                      m_logicalSize    = {420, 935};
    QSize                      m_bufferSize;
    std::optional<QSize>       m_pendingLogical;
    uint32_t                   m_lastSerial     = 0;
    bool                       m_configured     = false;

    // ввод
    QPointF                    m_pointerPos     = {0, 0};
    Qt::MouseButtons           m_pointerButtons = Qt::NoButton;

    bool setupRegistry();
    bool setupSurface();
    bool waitConfigure();
    QSize bufferSizeFor(QSize logical) const;
    bool createPool(QSize px);
    void destroyBuffer(WaylandGpuBuffer* b);
    void dispatch();
    void flush();
    void onFrameDone();
    void onBufferRelease(WaylandGpuBuffer* b);

    static void registryGlobal(void* data, wl_registry* reg, uint32_t name, const char* iface, uint32_t version);
    static void registryRemove(void* data, wl_registry* reg, uint32_t name);
    static void seatCaps(void* data, wl_seat* seat, uint32_t caps);
    static void seatName(void* data, wl_seat* seat, const char* name);
    static void wmBasePing(void* data, xdg_wm_base* base, uint32_t serial);
    static void preferredScale(void* data, wp_fractional_scale_v1* fs, uint32_t scale);
    static void bufferRelease(void* data, wl_buffer* buffer);
    static void pointerEnter(void* data, wl_pointer* p, uint32_t serial, wl_surface* s, wl_fixed_t sx, wl_fixed_t sy);
    static void pointerLeave(void* data, wl_pointer* p, uint32_t serial, wl_surface* s);
    static void pointerMotion(void* data, wl_pointer* p, uint32_t time, wl_fixed_t sx, wl_fixed_t sy);
    static void pointerButton(void* data, wl_pointer* p, uint32_t serial, uint32_t time, uint32_t button, uint32_t state);
    static void pointerAxis(void* data, wl_pointer* p, uint32_t time, uint32_t axis, wl_fixed_t value);
    static void pointerFrame(void* data, wl_pointer* p);
    static void xdgSurfaceConfigure(void* data, xdg_surface* s, uint32_t serial);
    static void toplevelConfigure(void* data, xdg_toplevel* t, int32_t w, int32_t h, wl_array* states);
    static void toplevelClose(void* data, xdg_toplevel* t);
    static void frameDone(void* data, wl_callback* cb, uint32_t serial);
};
