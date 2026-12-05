// hypr-menu — software-путь (резерв). QPA wayland (wl_shm) + QT_QUICK_BACKEND=software.
// Используется, когда GPU-путь (hypr-menu, main.cpp) недоступен: menu.sh выбирает по HYPR_MENU_SOFTWARE=1.
// Окно-обёртка создаётся вручную: main.qml имеет корень Item (общий для обоих бинарей).
#include "jnishim.h"
#include "session.h"

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QUrl>
#include <cstdio>

int main(int argc, char** argv) {
    qputenv("QT_QUICK_BACKEND", "software"); // рендер в wl_shm
    QString jniError;
    if (!installFakeJavaVM(&jniError)) {
        std::fprintf(stderr, "jnishim: %s\n", qPrintable(jniError));
        return 1;
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName("hypr-menu");

    QQmlEngine engine;
    engine.rootContext()->setContextProperty("Session", new Session());
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH", "/data/local/tmp/qmlshell/qml"));

    QQmlComponent component(&engine, QUrl::fromLocalFile(QString::fromLocal8Bit(argc > 1 ? argv[1] : "/data/local/tmp/hypr/menu/main.qml")));
    if (component.isError()) {
        fprintf(stderr, "qml: %s\n", qPrintable(component.errorString()));
        return 1;
    }
    QQuickItem* rootItem = qobject_cast<QQuickItem*>(component.create());
    if (!rootItem) {
        fprintf(stderr, "qml: root is not an Item\n");
        return 1;
    }

    QQuickWindow window;
    rootItem->setParentItem(window.contentItem());
    // размер рута — вручную (contentItem у обычного окна растёт сам, но наш корень создан
    // до окна и без родителей; проще держать синхронно с окном)
    auto syncRoot = [&window, rootItem] { rootItem->setSize(QSizeF(window.width(), window.height())); };
    QObject::connect(&window, &QQuickWindow::widthChanged, rootItem, syncRoot);
    QObject::connect(&window, &QQuickWindow::heightChanged, rootItem, syncRoot);
    window.resize(420, 935);
    syncRoot();
    window.setColor(QColor(0x12, 0x12, 0x1E));
    window.show();
    QMetaObject::invokeMethod(rootItem, "show"); // появление меню запускает приложение (см. main.qml)

    QObject::connect(&engine, &QQmlEngine::quit, &app, &QCoreApplication::quit);
    return app.exec();
}
