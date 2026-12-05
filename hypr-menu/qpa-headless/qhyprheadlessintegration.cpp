// Реализация headless-платформы (см. qhyprheadlessintegration.h).
#include "qhyprheadlessintegration.h"

#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>
#include <QtCore/qjsonarray.h>
#include <QtCore/qjsondocument.h>
#include <QtCore/qjsonobject.h>
#include <QtGui/private/qeglpbuffer_p.h>

QT_BEGIN_NAMESPACE

QHyprHeadlessIntegration::QHyprHeadlessIntegration() {
    // Системный libEGL (PowerVR): тот же дисплей, что использует композитор. Wayland-платформы
    // у драйвера нет — wayland-egl интеграция Qt на этом устройстве не инициализируется никогда,
    // поэтому и не пытаемся.
    m_eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (m_eglDisplay != EGL_NO_DISPLAY) {
        EGLint major = 0, minor = 0;
        if (!eglInitialize(m_eglDisplay, &major, &minor))
            m_eglDisplay = EGL_NO_DISPLAY;
    }
    if (m_eglDisplay == EGL_NO_DISPLAY)
        qWarning("hyprheadless: eglGetDisplay/eglInitialize failed: 0x%x", eglGetError());

    m_screen.reset(new QHyprHeadlessScreen);
    QWindowSystemInterface::handleScreenAdded(m_screen.data(), true);
}

QHyprHeadlessIntegration::~QHyprHeadlessIntegration() {
    while (!m_screens.isEmpty())
        QWindowSystemInterface::handleScreenRemoved(m_screens.takeLast());

    if (m_eglDisplay != EGL_NO_DISPLAY)
        eglTerminate(m_eglDisplay);
}

bool QHyprHeadlessIntegration::hasCapability(Capability cap) const {
    switch (cap) {
    case MultipleWindows: return true;
    case ThreadedOpenGL: return false;   // один поток: у меню нет смысла в render thread
    case RhiBasedRendering: return true;
    default: return QPlatformIntegration::hasCapability(cap);
    }
}

QPlatformWindow* QHyprHeadlessIntegration::createPlatformWindow(QWindow* window) const {
    // Голый QPlatformWindow: геометрию и конфигурации xdg-shell ведёт наш wayland-код.
    return new QPlatformWindow(window);
}

QPlatformBackingStore* QHyprHeadlessIntegration::createPlatformBackingStore(QWindow* window) const {
    return new QHyprHeadlessBackingStore(window);
}

QPlatformOpenGLContext* QHyprHeadlessIntegration::createPlatformOpenGLContext(QOpenGLContext* context) const {
    if (m_eglDisplay == EGL_NO_DISPLAY)
        return nullptr;
    auto* share = context->shareContext() ? context->shareContext()->handle() : nullptr;
    return new QHyprHeadlessGLContext(context->format(), share, m_eglDisplay);
}

QPlatformOffscreenSurface* QHyprHeadlessIntegration::createPlatformOffscreenSurface(QOffscreenSurface* surface) const {
    if (m_eglDisplay == EGL_NO_DISPLAY)
        return nullptr;
    return new QEGLPbuffer(m_eglDisplay, surface->requestedFormat(), surface);
}

QAbstractEventDispatcher* QHyprHeadlessIntegration::createEventDispatcher() const {
    return createUnixEventDispatcher();
}

// Qt на Android спрашивает у платформы "AndroidDeviceName" (и EGL-ресурсы); null-интерфейс недопустим.
class QHyprHeadlessNativeInterface : public QPlatformNativeInterface {
public:
    explicit QHyprHeadlessNativeInterface(EGLDisplay display) : m_display(display) {
        ;
    }
    void* nativeResourceForIntegration(const QByteArray& resource) override {
        if (resource == "EglDisplay")
            return m_display;
        return nullptr; // "AndroidDeviceName" и прочие — не нужны
    }
    void* nativeResourceForContext(const QByteArray& resource, QOpenGLContext* context) override {
        auto* egl = context && context->handle() ? dynamic_cast<QHyprHeadlessGLContext*>(context->handle()) : nullptr;
        if (!egl)
            return nullptr;
        if (resource == "EglDisplay")
            return egl->eglDisplay();
        if (resource == "EglContext")
            return egl->nativeContext();
        if (resource == "EglConfig")
            return egl->config();
        return nullptr;
    }

private:
    EGLDisplay m_display;
};

QPlatformNativeInterface* QHyprHeadlessIntegration::nativeInterface() const {
    if (!m_nativeInterface)
        m_nativeInterface = new QHyprHeadlessNativeInterface(m_eglDisplay);
    return m_nativeInterface;
}

QPlatformFontDatabase* QHyprHeadlessIntegration::fontDatabase() const {
    if (!m_fontDatabase)
        m_fontDatabase = new QFreeTypeFontDatabase();
    return m_fontDatabase;
}

QStringList QHyprHeadlessIntegration::themeNames() const {
    return QStringList(QStringLiteral("hyprheadless"));
}

QPlatformTheme* QHyprHeadlessIntegration::createPlatformTheme(const QString& name) const {
    return name == QLatin1String("hyprheadless") ? new QHyprHeadlessTheme() : nullptr;
}

QT_END_NAMESPACE
