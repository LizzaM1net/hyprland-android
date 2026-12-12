// pixel-test — сканер физических пикселей панели.
//
// Панель скруглённая (радиус — не обязательно окружность) и с cutout, поэтому
// форму угла нужно снять попиксельно. Окно QML живёт в ЛОГИЧЕСКИХ пикселях
// (420×935 при dpr 3.2), а тестировать надо ФИЗИЧЕСКИЕ (1344×2992): один белый
// пиксель в QImage размером с панель ищет первый видимый пиксель каждой строки.
//
// QImage выдаётся QML через QQuickImageProvider ("image://px/v<N>"); Image
// растянут на всё окно 1:1 (smooth:false → GL_NEAREST — тексель = пиксель
// панели ровно). Кнопки/текст — обычный QML поверх, в логических пикселях.
//
// Протокол (левый верхний угол):
//   ←/→      — двигать белый пиксель по строке (удержание = автоповтор)
//   DONE     — x первой видимой позиции: пиксель зелёный,
//              активный → (0, y+1)
//   ↑        — на строку выше (undo): активный на сохранённый x той строки
//   toggle   — показать/спрятать метки завершённых строк
// Зелёные — первые видимые пиксели строк. Красные метки НЕ ставятся: крайние
// пиксели матрицы неполноценные (светятся только красным субпикселем), метка
// «последнего невидимого» всё равно видна на панели и только мешает.
#include <QGuiApplication>
#include <QImage>
#include <QFileInfo>
#include <QPoint>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickView>
#include <QUrl>
#include <QWindow>
#include <cstdio>

class PixelTexture : public QQuickImageProvider
{
    Q_OBJECT
    // активный белый пиксель, физические координаты
    Q_PROPERTY(int px READ px NOTIFY changed)
    Q_PROPERTY(int py READ py NOTIFY changed)
    // растёт при каждом изменении картинки — QML меняет source → перезагрузка
    Q_PROPERTY(int version READ version NOTIFY changed)
    Q_PROPERTY(QString info READ info NOTIFY changed)
    // рисовать ли метки завершённых строк (зелёные)
    Q_PROPERTY(bool showMarks READ showMarks WRITE setShowMarks NOTIFY changed)

public:
    explicit PixelTexture(QWindow *window, QObject *parent = nullptr)
        : QQuickImageProvider(QQuickImageProvider::Image)
        , m_window(window)
    {
    }

    int px() const { return m_x; }
    int py() const { return m_y; }
    int version() const { return m_version; }
    QString info() const { return m_info; }
    bool showMarks() const { return m_showMarks; }
    Q_INVOKABLE void setShowMarks(bool on)
    {
        if (m_showMarks == on)
            return;
        m_showMarks = on;
        bump();
    }

    // Кадр собирается из модели: чёрный фон + метки строк + белый пиксель.
    // copy-on-write отдаёт Quick'у снимок — мутации не рвут текущую выгрузку.
    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        if (m_base.isNull()) {
            if (size)
                *size = QSize();
            return QImage();
        }
        QImage img = m_base;
        const QColor white(255, 255, 255);
        const QColor green(0, 255, 0);
        if (m_showMarks) {
            for (auto it = m_saved.cbegin(); it != m_saved.cend(); ++it) {
                const int y = it.key();
                const int x = it.value();
                if (x >= 0 && x < m_w)
                    img.setPixelColor(x, y, green);
            }
        }
        if (m_x >= 0 && m_x < m_w && m_y >= 0 && m_y < m_h)
            img.setPixelColor(m_x, m_y, white);
        if (size)
            *size = QSize(m_w, m_h);
        return img;
    }

    // Размер текстуры = окно (логические) × DPR окна. В вызов прилетает
    // логический размер Image (после configure композитора), dpr берём у окна:
    // fractional-scale до configure может быть промежуточным, поэтому
    // ensureSize также дергается на каждом кадре (frameSwapped) до совпадения.
    Q_INVOKABLE void ensureSize(int logicalW, int logicalH)
    {
        if (logicalW <= 0 || logicalH <= 0)
            return;
        const QWindow *w = m_window.data();
        if (!w)
            return;
        const qreal dpr = w->devicePixelRatio();
        const int pw = qRound(logicalW * dpr);
        const int ph = qRound(logicalH * dpr);
        if (pw == m_w && ph == m_h)
            return;
        m_w = pw;
        m_h = ph;
        m_base = QImage(m_w, m_h, QImage::Format_RGB32);
        m_base.fill(Qt::black);
        if (m_x >= m_w)
            m_x = m_w - 1;
        if (m_y >= m_h)
            m_y = m_h - 1;
        m_info = QStringLiteral("%1×%2 @ dpr %3 (win %4×%5)")
                     .arg(m_w).arg(m_h)
                     .arg(dpr, 0, 'g', 4)
                     .arg(logicalW).arg(logicalH);
        std::fprintf(stderr, "pixel-test: texture %dx%d (logical %dx%d, dpr %g)\n",
                     m_w, m_h, logicalW, logicalH, dpr);
        bump();
    }

    Q_INVOKABLE void moveLeft()
    {
        if (m_x > 0) {
            --m_x;
            bump();
        }
    }

    Q_INVOKABLE void moveRight()
    {
        if (m_x < m_w - 1) {
            ++m_x;
            bump();
        }
    }

    // Первый видимый пиксель текущей строки: зелёный здесь, активный — в
    // начало следующей строки. Метка строки перезаписывается новым DONE.
    Q_INVOKABLE void done()
    {
        if (m_y >= m_h)
            return;
        m_saved.insert(m_y, m_x);
        if (m_y + 1 < m_h) {
            ++m_y;
            m_x = 0;
        }
        bump();
    }

    // Строка выше (undo): активный на сохранённый x (или 0); метка остаётся
    // до нового DONE на этой строке.
    Q_INVOKABLE void undo()
    {
        if (m_y <= 0)
            return;
        --m_y;
        m_x = m_saved.value(m_y, 0);
        bump();
    }

signals:
    void changed();

private:
    void bump()
    {
        ++m_version;
        emit changed();
    }

    QPointer<QWindow> m_window;
    QImage m_base; // чёрный фон; кадр = copy-on-write + метки
    QMap<int, int> m_saved; // строка → x первого видимого пикселя
    bool m_showMarks = true;
    int m_w = 0;
    int m_h = 0;
    int m_x = 0;
    int m_y = 0;
    int m_version = 0;
    QString m_info;
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "wayland");

    QGuiApplication app(argc, argv);
    app.setApplicationName("pixel-test");
    app.setDesktopFileName("pixel-test");

    QQuickView view;
    auto *tex = new PixelTexture(&view);
    view.engine()->addImageProvider(QStringLiteral("px"), tex);
    view.rootContext()->setContextProperty(QStringLiteral("Tex"), tex);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setTitle("pixel-test");
    view.setColor(Qt::black);
    // qml рядом с бинарником (staging) или в /usr/share/hypr/pixel-test (rootfs-пакет)
    QString qml = QString("%1/main.qml").arg(QCoreApplication::applicationDirPath());
    if (!QFileInfo::exists(qml))
        qml = QStringLiteral("/usr/share/hypr/pixel-test/main.qml");
    view.setSource(QUrl::fromLocalFile(qml));
    QObject::connect(view.engine(), &QQmlEngine::quit, &app, &QCoreApplication::quit);
    // dpr может уточниться после configure (fractional-scale): проверяем на каждом кадре
    QObject::connect(&view, &QQuickView::frameSwapped, tex, [&view, tex] {
        tex->ensureSize(view.width(), view.height());
    });

    view.setVisibility(QWindow::FullScreen);
    view.show();
    return app.exec();
}

#include "main.moc"
