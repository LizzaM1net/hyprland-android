// hypr-vsync — полноэкранный градиент, счётчик FPS, кнопка выхода.
// Стоковый wayland-egl QPA (как hypr-menu).
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QTimer>
#include <cstdio>

class FpsMeter : public QObject {
    Q_OBJECT
    Q_PROPERTY(int fps READ fps NOTIFY fpsChanged)

public:
    explicit FpsMeter(QObject *parent = nullptr) : QObject(parent) {
        m_wall.start();
        connect(&m_timer, &QTimer::timeout, this, [this] {
            m_fps = m_frames;
            m_frames = 0;
            emit fpsChanged();
        });
        m_timer.start(1000);
    }

    int fps() const { return m_fps; }

    void onFrame() {
        ++m_frames;
        ++m_total;
    }

    qint64 elapsedMs() const { return m_wall.elapsed(); }
    int totalFrames() const { return m_total; }

signals:
    void fpsChanged();

private:
    QTimer m_timer;
    QElapsedTimer m_wall;
    int m_frames = 0;
    int m_fps = 0;
    int m_total = 0;
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "wayland");

    QGuiApplication app(argc, argv);
    app.setApplicationName("hypr-vsync");
    app.setDesktopFileName("hypr-vsync");

    FpsMeter fps;
    QQuickView view;
    view.engine()->rootContext()->setContextProperty("Fps", &fps);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setTitle("hypr-vsync");
    view.setColor(Qt::black);
    // qml рядом с бинарником (staging) или в /usr/share/hypr/vsync (rootfs-пакет)
    QString qml = QString("%1/main.qml").arg(QCoreApplication::applicationDirPath());
    if (!QFileInfo::exists(qml))
        qml = QStringLiteral("/usr/share/hypr/vsync/main.qml");
    view.setSource(QUrl::fromLocalFile(qml));
    QObject::connect(view.engine(), &QQmlEngine::quit, &app, &QCoreApplication::quit);
    QObject::connect(&view, &QQuickView::frameSwapped, &fps, &FpsMeter::onFrame);

    view.setVisibility(QWindow::FullScreen);
    view.show();
    const int rc = app.exec();
    std::fprintf(stderr, "hypr-vsync: %d frames in %lld ms, last fps=%d\n",
                 fps.totalFrames(), static_cast<long long>(fps.elapsedMs()), fps.fps());
    return rc;
}

#include "main.moc"
