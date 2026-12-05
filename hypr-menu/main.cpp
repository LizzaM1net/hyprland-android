// hypr-menu — меню сессии Hyprland, GPU-путь.
//
// Quick рисует сцену прямо в экранный буфер (никакого offscreen-буфера и копирований):
//   QQuickRenderTarget::fromOpenGLTexture(текстура = EGLImage графики AHardwareBuffer)
//   → буфер отдаётся композитору как wl_buffer (linux-dmabuf) → Hyprland компонует его на экран.
// QQuickRenderControl здесь — просто способ сказать Quick, в какую текстуру рисовать; за
// представление кадра отвечает наш wayland-клиент (waylandwm.cpp), т.к. EGL-драйвер устройства
// не имеет Wayland-платформы (только EGL_KHR_platform_android).
// QPA-плагин hyprheadless (qpa-headless/) даёт EGL-контекст и шрифты, ввода и окон у него нет.
// Запуск: menu.sh (env: WAYLAND_DISPLAY/XDG_RUNTIME_DIR/QT_PLUGIN_PATH/QT_QPA_FONTDIR).
#include "jnishim.h"
#include "session.h"
#include "waylandwm.h"

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QQuickGraphicsDevice>
#include <QQuickItem>
#include <QQuickRenderTarget>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QTimer>
#include <QUrl>
#include <QElapsedTimer>
#include <QSocketNotifier>
#include <optional>
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>

namespace {

struct MenuApp {
    QOpenGLContext       glContext;
    QOffscreenSurface    offscreen;
    QQuickRenderControl  control;
    QQuickWindow         window{&control}; // окно под RenderControl: обычный render loop его не трогает
    QQmlEngine           engine;
    QQuickItem*          rootItem          = nullptr;
    WaylandWm            wm;
    bool                 initialized       = false;
    bool                 dirty             = false;   // сцена изменилась — нужен кадр
    bool                 rendering         = false;   // sceneChanged может прилететь внутри sync()
    int                  frames            = 0;
    int                  sceneChangedCount = 0;       // отладка (HYPR_MENU_DEBUG)
    int                  renderRequestedCount = 0;
    bool                 forceRender       = false;   // отладка: перерисовать кадр даже без изменений сцены
    QElapsedTimer        sinceChange;                 // время с последнего изменения сцены (KEEP_RENDERING_MS)
    QElapsedTimer        sinceSubmit;                 // время с последнего commit'а кадра (MIN_FRAME_MS)
    bool                 frameTickQueued = false;
    std::optional<QSize> pendingLogical;               // размер от композитора, ждёт применения
    QTimer               resizeTimer;                  // коалесцирует resize + смену масштаба в одно пересоздание пула
    QTimer               settleTimer;                  // после последнего изменения: окно устаканилось — можно показывать
    bool                 shown             = false;

    bool initGl();
    bool loadQml(const QString& path);
    bool startWm();
    void requestRender();
    void renderIfDue();
    void onResized(QSize logical);
    void applyResize();
    void applyInput(QEvent::Type type, const QPointF& pos, Qt::MouseButton button, Qt::MouseButtons buttons);
};

// Композитор присылает дробный масштаб и окончательный размер уже после мапа окна. Чтобы не показать
// переходные кадры (не тот масштаб), пересоздания пула коалесцируем, а появление меню запускаем
// только когда за SETTLE_MS ничего не менялось.
static constexpr int RESIZE_COALESCE_MS = 30;
static constexpr int SETTLE_MS          = 120;
// QML-анимации под RenderControl продвигаются только пока идут кадры. Поэтому после любого изменения
// сцены кадры идут подряд (по frame callback) ещё столько времени — анимации успевают доехать, —
// затем рендер останавливается и статичное окно не нагружает ни GPU, ни композитор.
static constexpr int KEEP_RENDERING_MS  = 600;
// Pacing кадров задаём сами (панель 120 Гц): frame callback композитора приходит не по vsync
// (Hyprland шлёт его только на кадре без damage), поэтому он — лишь подсказка, а не тактовый генератор.
static constexpr int MIN_FRAME_MS       = 8;

bool MenuApp::initGl() {
    QSurfaceFormat fmt = QSurfaceFormat::defaultFormat();
    fmt.setRenderableType(QSurfaceFormat::OpenGLES);
    fmt.setVersion(3, 0);
    fmt.setRedBufferSize(8);
    fmt.setGreenBufferSize(8);
    fmt.setBlueBufferSize(8);
    fmt.setAlphaBufferSize(8);
    fmt.setDepthBufferSize(24);
    fmt.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(fmt);

    glContext.setFormat(fmt);
    if (!glContext.create()) {
        qWarning("hypr-menu: QOpenGLContext::create failed");
        return false;
    }

    offscreen.setFormat(fmt);
    offscreen.create();
    if (!glContext.makeCurrent(&offscreen)) {
        qWarning("hypr-menu: initial makeCurrent failed");
        return false;
    }

    window.setGraphicsDevice(QQuickGraphicsDevice::fromOpenGLContext(&glContext));
    if (!control.initialize()) {
        qWarning("hypr-menu: QQuickRenderControl::initialize failed");
        return false;
    }

    window.setColor(QColor(0x12, 0x12, 0x1E));
    return true;
}

bool MenuApp::loadQml(const QString& path) {
    engine.rootContext()->setContextProperty("Session", new Session());
    // QML-модули QtQml/QtQuick — из рантайма qmlshell (пребилд Qt for Android)
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH", "/data/local/tmp/qmlshell/qml"));

    QQmlComponent component(&engine, QUrl::fromLocalFile(path));
    if (component.isError()) {
        qWarning("hypr-menu: QML errors: %s", qPrintable(component.errorString()));
        return false;
    }
    rootItem = qobject_cast<QQuickItem*>(component.create());
    if (!rootItem) {
        qWarning("hypr-menu: QML root is not an Item");
        return false;
    }
    rootItem->setParentItem(window.contentItem());
    // contentItem у RenderControl-окна сам не растёт — размер корня ведём вручную
    auto syncRoot = [this] { rootItem->setSize(QSizeF(window.width(), window.height())); };
    QObject::connect(&window, &QQuickWindow::widthChanged, rootItem, syncRoot);
    QObject::connect(&window, &QQuickWindow::heightChanged, rootItem, syncRoot);
    return true;
}

bool MenuApp::startWm() {
    if (!wm.start("hypr-menu", &glContext, &offscreen))
        return false;

    // Quick работает в физических пикселях буфера (QML так и рассчитан, dpr = 1); логический размер
    // поверхности (logical = buffer / scale) композитору сообщает viewport в WaylandWm.
    window.setGeometry(0, 0, wm.bufferSize().width(), wm.bufferSize().height());
    return true;
}

// Отрисовать кадр, если он нужен и можно: не чаще одного кадра на frame callback (vsync
// композитора) и только в свободный буфер. Cadр, в который ничего не нарисовано, не коммитится.
void MenuApp::renderIfDue() {
    if (rendering)
        return;
    if (!initialized || wm.framePending())
        return;
    // кадр нужен, если сцена изменилась, или ещё не истёк «анимационный» период после изменения
    if (!dirty && (!sinceChange.isValid() || sinceChange.elapsed() > KEEP_RENDERING_MS))
        return;

    // pacing: не раньше MIN_FRAME_MS после предыдущего commit'а; остаток ждём таймером
    if (sinceSubmit.isValid() && sinceSubmit.elapsed() < MIN_FRAME_MS) {
        if (!frameTickQueued) {
            frameTickQueued = true;
            QTimer::singleShot(MIN_FRAME_MS - sinceSubmit.elapsed(), &window, [this] {
                frameTickQueued = false;
                renderIfDue();
            });
        }
        return;
    }

    WaylandGpuBuffer* buf = wm.acquireBuffer();
    if (!buf)
        return; // оба буфера у композитора — продолжим по release

    rendering = true;
    dirty     = false; // изменения, случившиеся во время sync(), попросят следующий кадр

    const QSize px = wm.bufferSize(); // физические пиксели буфера (logical * scale монитора)
    QQuickRenderTarget rt = QQuickRenderTarget::fromOpenGLTexture(buf->texture, px);
    rt.setDevicePixelRatio(1.0);
    // dma-buf: строка 0 = верх изображения (как у wl_shm и кадровых буферов KMS); GL по умолчанию
    // рисует снизу вверх — переворачиваем сцену, иначе композитор показывает окно вверх ногами.
    rt.setMirrorVertically(true);
    window.setRenderTarget(rt);

    bool rendered = false;
    if (glContext.makeCurrent(&offscreen)) {
        control.polishItems();
        control.beginFrame();
        if (qEnvironmentVariableIsSet("HYPR_MENU_PATTERN")) {
            // тест буфера: красный экран + белая полоса слева (проверка layout/ориентации)
            glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            rendered = true;
        } else {
            // forceRender — отладочный кадр по SIGUSR1 (sync() при этом может быть false)
            if (forceRender || control.sync()) {
                control.render();
                rendered = true;
            }
            forceRender = false;
        }
        control.endFrame();
    }

    if (rendered) {
        // HYPR_MENU_ARM=<файл> — взвести запись кадров панели (AQ_PANEL_RECORD в бэкенде) перед первым кадром
        static const QByteArray armFile = qgetenv("HYPR_MENU_ARM");
        if (frames == 0 && !armFile.isEmpty()) {
            if (int fd = open(armFile.constData(), O_CREAT | O_WRONLY | O_TRUNC, 0666); fd >= 0)
                close(fd);
        }
        wm.submitBuffer(buf);
        sinceSubmit.start();

        // HYPR_MENU_DUMP=<префикс> — CPU-дамп памяти буфера: кадр 4 и первый кадр с opacity=1 (отладка ориентации)
        static const QByteArray dumpPrefix = qgetenv("HYPR_MENU_DUMP");
        static bool            finalDumped = false;
        const bool             dumpFinal   = rootItem->opacity() >= 0.999f;
        if (!dumpPrefix.isEmpty() && (frames == 4 || (dumpFinal && !finalDumped))) {
            finalDumped = finalDumped || dumpFinal;
            void* p = nullptr;
            if (AHardwareBuffer_lock(buf->ahb, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, -1, nullptr, &p) == 0 && p) {
                const QByteArray path = dumpPrefix + "." + QByteArray::number(frames) + ".raw";
                if (FILE* f = fopen(path.constData(), "wb")) {
                    fwrite(p, 1, size_t(buf->stride) * px.height(), f);
                    fclose(f);
                    qInfo("hypr-menu: buffer dump frame %d -> %s", frames, path.constData());
                }
                AHardwareBuffer_unlock(buf->ahb, nullptr);
            }
        }
    } else
        wm.discardBuffer(buf);

    rendering = false;

    frames += rendered;
    if (rendered && qEnvironmentVariableIsSet("HYPR_MENU_DEBUG")) {
        static QElapsedTimer sinceFirst;
        static int           firstFrameNo = 0;
        if (!sinceFirst.isValid()) {
            sinceFirst.start();
            firstFrameNo = frames;
        }
        if ((frames - firstFrameNo) % 4 == 0)
            qInfo("hypr-menu: frame %d t=%lldms %dx%d opacity %.3f sceneChanged=%d renderRequested=%d", frames, sinceFirst.elapsed(), px.width(), px.height(),
                  rootItem->opacity(), sceneChangedCount, renderRequestedCount);
    }

}

// размер/масштаб от композитора: применяем не сразу — за короткий срок обычно приходят и то, и другое
void MenuApp::onResized(QSize logical) {
    pendingLogical = logical;
    resizeTimer.start(RESIZE_COALESCE_MS);
    settleTimer.start(SETTLE_MS);
}

void MenuApp::applyResize() {
    if (!pendingLogical)
        return;
    const QSize logical = *pendingLogical;
    pendingLogical.reset();
    if (!wm.resize(logical)) {
        qWarning("hypr-menu: resize to %dx%d failed", logical.width(), logical.height());
        return;
    }
    window.setGeometry(0, 0, wm.bufferSize().width(), wm.bufferSize().height());
    requestRender();
}

void MenuApp::requestRender() {
    dirty = true;
    sinceChange.start();
    renderIfDue();
}

void MenuApp::applyInput(QEvent::Type type, const QPointF& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
    // wayland даёт координаты в logical-пикселях поверхности; Quick-окно — в физических
    const QPointF scaled = pos * wm.scale();
    QMouseEvent me(type, scaled, scaled, button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &me);
}

} // namespace

int main(int argc, char** argv) {
    // RHI строго на OpenGL (ES): у нас EGL_DEFAULT_DISPLAY и никакой другой графики нет
    qputenv("QSG_RHI_BACKEND", "opengl");

    QString jniError;
    if (!installFakeJavaVM(&jniError)) {
        std::fprintf(stderr, "jnishim: %s\n", qPrintable(jniError));
        return 1;
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("hypr-menu");

    MenuApp appState;

    if (!appState.initGl())
        return 1;
    if (!appState.loadQml(QString::fromLocal8Bit(argc > 1 ? argv[1] : "/data/local/tmp/hypr/menu/main.qml")))
        return 1;

    // wayland: configure → пул буферов → первый кадр
    QObject::connect(&appState.wm, &WaylandWm::configured, &appState.window, [&appState] {
        appState.initialized = true;
        appState.settleTimer.start(SETTLE_MS); // fractional-scale может не прийти вовсе — показываем и так
        appState.requestRender();
    });
    QObject::connect(&appState.wm, &WaylandWm::resized, &appState.window, [&appState](QSize logical) { appState.onResized(logical); });

    appState.resizeTimer.setSingleShot(true);
    appState.settleTimer.setSingleShot(true);
    QObject::connect(&appState.resizeTimer, &QTimer::timeout, &appState.window, [&appState] { appState.applyResize(); });
    // окно замаплено, размер и масштаб не менялись SETTLE_MS — показываем меню (запуск fade в QML)
    QObject::connect(&appState.settleTimer, &QTimer::timeout, &appState.window, [&appState] {
        if (qEnvironmentVariableIsSet("HYPR_MENU_DEBUG"))
            qInfo("hypr-menu: settled (shown=%d, root=%p)", int(appState.shown), appState.rootItem);
        if (appState.shown || !appState.rootItem)
            return;
        appState.shown = true;
        // Прогрев: первый кадр с opacity < 1 у Quick рендерит всё поддерево через отдельный слой
        // (создание FBO и шейдера ~200 мс в GUI-потоке). Делаем это заранее на невидимой прозрачности,
        // иначе появление меню начинается с длинной ступеньки.
        appState.rootItem->setProperty("opacity", 0.004f);
        appState.requestRender();
        QTimer::singleShot(80, &appState.window, [&appState] {
            if (!QMetaObject::invokeMethod(appState.rootItem, "show"))
                qWarning("hypr-menu: QML root has no show() function");
        });
    });
    // предыдущий кадр показан / буфер освобождён — можно рисовать следующий (если он нужен)
    QObject::connect(&appState.wm, &WaylandWm::ready, &appState.window, [&appState] { appState.renderIfDue(); });
    // сцена изменилась (анимации, hover и т.п.) — нужен кадр
    QObject::connect(&appState.control, &QQuickRenderControl::sceneChanged, &appState.window, [&appState] {
        appState.sceneChangedCount++;
        appState.requestRender();
    });
    QObject::connect(&appState.control, &QQuickRenderControl::renderRequested, &appState.window, [&appState] {
        appState.renderRequestedCount++;
        appState.requestRender();
    });
    QObject::connect(&appState.wm, &WaylandWm::pointerMoved, &appState.window, [&appState](QPointF pos, Qt::MouseButtons buttons) {
        appState.applyInput(QEvent::MouseMove, pos, Qt::NoButton, buttons);
        appState.requestRender();
    });
    QObject::connect(&appState.wm, &WaylandWm::pointerClicked, &appState.window, [&appState](int button, bool pressed, QPointF pos, Qt::MouseButtons buttons) {
        const Qt::MouseButton mb = button == 0 ? Qt::LeftButton : button == 1 ? Qt::MiddleButton : Qt::RightButton;
        appState.applyInput(pressed ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, pos, mb, buttons);
        appState.requestRender();
    });
    QObject::connect(&appState.wm, &WaylandWm::closed, &app, [] { QCoreApplication::quit(); });

    if (!appState.startWm())
        return 1;

    QObject::connect(&appState.engine, &QQmlEngine::quit, &app, &QCoreApplication::quit);

    // Отладка: kill -USR1 <pid> — принудительно отрисовать и закоммитить кадр (например, чтобы снять
    // статичное окно записью AQ_PANEL_RECORD, которая закрывается только по кадрам).
    static int pokePipe[2];
    if (pipe(pokePipe) == 0) {
        fcntl(pokePipe[0], F_SETFL, O_NONBLOCK);
        fcntl(pokePipe[1], F_SETFL, O_NONBLOCK);
        auto* pokeNotifier = new QSocketNotifier(pokePipe[0], QSocketNotifier::Read, &app);
        const int pokeFd = pokePipe[0];
        QObject::connect(pokeNotifier, &QSocketNotifier::activated, &app, [&appState, pokeFd](QSocketDescriptor, QSocketNotifier::Type) {
            char c;
            while (read(pokeFd, &c, 1) == 1) {
                ;
            }
            appState.forceRender = true;
            appState.dirty       = true;
            appState.renderIfDue();
        });
        struct sigaction sa{};
        sa.sa_handler = [](int) { write(pokePipe[1], "p", 1); };
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = SA_RESTART;
        sigaction(SIGUSR1, &sa, nullptr);
    }

    return app.exec();
}
