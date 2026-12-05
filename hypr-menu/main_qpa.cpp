// hypr-menu-egl — GPU-путь через СТОКОВЫЙ wayland-egl QPA.
//
// Никаких RenderControl / waylandwm / hyprheadless: Quick → RHI/OpenGL →
// QOpenGLContext (wayland QPA) → qt-plugin-wayland-egl (слинкован с ws-egl
// обёрткой libEGLws.so) → eglGetPlatformDisplay(WAYLAND) → fake ANativeWindow
// → вендор EGL (PowerVR) → AHardwareBuffer → linux-dmabuf → Hyprland.
// Zero-copy путь тот же, что у wsegl-probe, но окно создаёт Qt.
//
// jnishim — до QGuiApplication (см. docs/qt-android-standalone.md).
#include "jnishim.h"
#include "session.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <cstdio>

int main(int argc, char **argv)
{
    QString jniError;
    if (!installFakeJavaVM(&jniError))
        std::fprintf(stderr, "jnishim: %s\n", qPrintable(jniError));

    qputenv("QT_QPA_PLATFORM", "wayland");

    QGuiApplication app(argc, argv);

    QQuickView view(QUrl(QString("file://%1/main.qml").arg(QCoreApplication::applicationDirPath())));
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setColor(QColor(0x12, 0x12, 0x1E));          // цвет скрима — до загрузки QML
    view.engine()->rootContext()->setContextProperty("Session", new Session());
    QObject::connect(view.engine(), &QQmlEngine::quit, &app, &QCoreApplication::quit);

    // меню сессии — на весь экран (xdg_toplevel.set_fullscreen; Hyprland выполняет)
    view.setVisibility(QWindow::FullScreen);

    // появление main.qml (fade-in) — после того как окно получило размер и первый кадр
    QObject::connect(&view, &QQuickView::frameSwapped, [&view] {
        static bool shown = false;
        if (shown)
            return;
        shown = true;
        if (QQuickItem *root = view.rootObject())
            QMetaObject::invokeMethod(root, "show"); // нет метода — просто false
    });

    view.show();
    return app.exec();
}
