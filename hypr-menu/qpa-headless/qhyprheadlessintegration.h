// hypr-menu headless QPA: минимальная платформа для QGuiApplication без оконной системы.
// Нужен только ради: QOpenGLContext поверх EGL (QEGLPlatformContext, EGL_DEFAULT_DISPLAY —
// системный libEGL PowerVR), шрифтов FreeType (QT_QPA_FONTDIR) и event loop.
// Никакого ввода и показа окон: поверх этого работает собственный wayland-клиент (waylandwm.cpp).
// По мотивам qtbase/src/plugins/platforms/offscreen (LGPL).
#pragma once

#include <qpa/qplatformintegration.h>
#include <qpa/qplatformtheme.h>
#include <qpa/qplatformscreen.h>
#include <qpa/qplatformbackingstore.h>
#include <qpa/qplatformnativeinterface.h>
#include <QtGui/private/qgenericunixeventdispatcher_p.h>
#include <QtGui/private/qfreetypefontdatabase_p.h>
#include <QtGui/private/qeglplatformcontext_p.h>

QT_BEGIN_NAMESPACE

class QHyprHeadlessScreen : public QPlatformScreen {
public:
    QRect geometry() const override { return QRect(0, 0, 1080, 2340); }
    QRect availableGeometry() const override { return geometry(); }
    int depth() const override { return 32; }
    QImage::Format format() const override { return QImage::Format_ARGB32_Premultiplied; }
};

// Заглушка: RenderControl-рендеринг никогда не пишет через бэкингстор.
class QHyprHeadlessBackingStore : public QPlatformBackingStore {
public:
    explicit QHyprHeadlessBackingStore(QWindow* w) : QPlatformBackingStore(w) {
        ;
    }
    QPaintDevice* paintDevice() override { return nullptr; }
    void resize(const QSize&, const QRegion&) override {
        ;
    }
};

class QHyprHeadlessGLContext : public QEGLPlatformContext {
public:
    QHyprHeadlessGLContext(const QSurfaceFormat& format, QPlatformOpenGLContext* share, EGLDisplay display)
        : QEGLPlatformContext(format, share, display) {
    }

    // Рендер всегда surfaceless (EGL_KHR_surfaceless_context у PowerVR есть) либо во FBO через
    // QQuickRenderControl: оконной EGL-поверхности у этой платформы нет по построению.
    EGLSurface eglSurfaceForPlatformSurface(QPlatformSurface*) override { return EGL_NO_SURFACE; }
};

class QHyprHeadlessTheme : public QPlatformTheme {
public:
    QVariant themeHint(ThemeHint h) const override {
        if (h == QPlatformTheme::StyleNames)
            return QStringList(QStringLiteral("Fusion"));
        return QPlatformTheme::themeHint(h);
    }
    const QFont* font(Font type = SystemFont) const override {
        static QFont systemFont(QStringLiteral("Roboto"), 12);
        static QFont fixedFont(QStringLiteral("monospace"), 12);
        switch (type) {
        case QPlatformTheme::SystemFont: return &systemFont;
        case QPlatformTheme::FixedFont: return &fixedFont;
        default: return nullptr;
        }
    }
};

class QHyprHeadlessIntegration : public QPlatformIntegration {
public:
    QHyprHeadlessIntegration();
    ~QHyprHeadlessIntegration() override;

    bool hasCapability(Capability cap) const override;
    QPlatformWindow* createPlatformWindow(QWindow* window) const override;
    QPlatformBackingStore* createPlatformBackingStore(QWindow* window) const override;
    QPlatformOpenGLContext* createPlatformOpenGLContext(QOpenGLContext* context) const override;
    QPlatformOffscreenSurface* createPlatformOffscreenSurface(QOffscreenSurface* surface) const override;
    QAbstractEventDispatcher* createEventDispatcher() const override;
    QPlatformFontDatabase* fontDatabase() const override;
    QStringList themeNames() const override;
    QPlatformTheme* createPlatformTheme(const QString& name) const override;
    // Обязателен: на Android qt_gl_resolve_extensions() зовёт
    // platformNativeInterface()->nativeResourceForIntegration("AndroidDeviceName") без null-check.
    QPlatformNativeInterface* nativeInterface() const override;

    EGLDisplay eglDisplay() const { return m_eglDisplay; }

private:
    mutable QPlatformFontDatabase*            m_fontDatabase    = nullptr;
    mutable QPlatformNativeInterface*         m_nativeInterface = nullptr;
    EGLDisplay                                m_eglDisplay      = EGL_NO_DISPLAY;
    QScopedPointer<QPlatformScreen>           m_screen;
    QList<QPlatformScreen*>                   m_screens;
};

QT_END_NAMESPACE
