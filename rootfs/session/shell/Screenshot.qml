// Кадр запрашивает quickshell (wlr-screencopy). Белый прямоугольник — подложка
// картинки: сначала он на весь экран (картинка под ним, в файл не попадает),
// потом уходит под картинку и едет с ней в левый нижний угол. Меньшая сторона
// картинки — 100, выступ рамки не масштабируется.
import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Io

QtObject {
    id: api

    signal shootRequested()

    function shoot() {
        shootRequested();
    }

    readonly property string saveDir: "/data/media/0/Pictures/Screenshots"

    // QtObject не принимает детей как default property — только явные свойства
    property Process publisher: Process {
        id: publish

        function fix(path) {
            var f = JSON.stringify(path);
            var d = JSON.stringify(api.saveDir);
            exec(["/system/bin/sh", "-c",
                "f=" + f + "; d=" + d + "; og=$(stat -c '%u:%g' \"$d\") && " +
                "chown \"$og\" -- \"$f\" && chmod 660 -- \"$f\" && " +
                "chcon u:object_r:media_rw_data_file:s0 -- \"$f\""]);
        }
    }

    property Variants windows: Variants {
        model: Quickshell.screens

        PanelWindow {
            id: win

            required property var modelData

            property bool busy: false
            property bool revealed: false
            property real t: 0
            readonly property real border: 6
            readonly property real thumbMin: 100
            property real thumbW: 100
            property real thumbH: 100

            visible: false
            color: "transparent"

            anchors {
                left: true
                right: true
                top: true
                bottom: true
            }
            exclusionMode: ExclusionMode.Ignore

            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: "quickshell:screenshot"
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.None

            function shoot() {
                if (busy)
                    return;
                busy = true;
                revealed = false;
                t = 0;
                stage.opacity = 1;
                visible = false;
                view.captureSource = null;
                view.captureSource = modelData;
            }

            // Скрытое окно ещё 100×100 (дефолт implicit). Пропорции берём у кадра,
            // иначе белый прямоугольник — квадрат, а картинка вписана внутрь с полями.
            function placeThumb() {
                var sw = view.sourceSize.width;
                var sh = view.sourceSize.height;
                if (sw < 1 || sh < 1) {
                    sw = modelData.width;
                    sh = modelData.height;
                }
                if (sw < 1 || sh < 1)
                    return;
                if (sw <= sh) {
                    thumbW = thumbMin;
                    thumbH = thumbMin * sh / sw;
                } else {
                    thumbH = thumbMin;
                    thumbW = thumbMin * sw / sh;
                }
            }

            function saveFrame() {
                var stamp = Qt.formatDateTime(new Date(), "yyyyMMdd-HHmmss");
                var path = api.saveDir + "/Screenshot_" + stamp + ".png";
                var sz = view.sourceSize;
                var done = function (result) {
                    var ok = result.saveToFile(path);
                    console.log("screenshot:", path, ok);
                    if (ok)
                        publish.fix(path);
                };
                if (sz.width > 0)
                    view.grabToImage(done, Qt.size(sz.width, sz.height));
                else
                    view.grabToImage(done);
            }

            Connections {
                target: api
                function onShootRequested() {
                    win.shoot();
                }
            }

            Item {
                id: stage
                anchors.fill: parent

                Rectangle {
                    color: "white"
                    z: win.revealed ? 0 : 2
                    x: view.x - win.border
                    y: view.y - win.border
                    width: view.width + win.border * 2
                    height: view.height + win.border * 2
                }

                ScreencopyView {
                    id: view
                    z: 1
                    x: win.border * win.t
                    y: (win.height - win.thumbH - win.border) * win.t
                    width: win.width + (win.thumbW - win.width) * win.t
                    height: win.height + (win.thumbH - win.height) * win.t

                    onHasContentChanged: {
                        if (!hasContent)
                            return;
                        win.placeThumb();
                        win.t = 0;
                        win.revealed = false;
                        win.visible = true;
                        grabTimer.restart();
                    }
                    onStopped: {
                        if (!hasContent) {
                            win.visible = false;
                            win.busy = false;
                        }
                    }
                }
            }

            // кадр уже в текстуре; белый прямоугольник сверху, чтобы вспышка не попала в grab
            Timer {
                id: grabTimer
                interval: 40
                onTriggered: {
                    win.saveFrame();
                    flashTimer.restart();
                }
            }
            Timer {
                id: flashTimer
                interval: 140
                onTriggered: {
                    win.revealed = true;
                    pauseTimer.restart();
                }
            }
            Timer {
                id: pauseTimer
                interval: 90
                onTriggered: moveAnim.restart()
            }
            NumberAnimation {
                id: moveAnim
                target: win
                property: "t"
                from: 0
                to: 1
                duration: 340
                easing.type: Easing.OutCubic
                onFinished: cornerTimer.restart()
            }
            Timer {
                id: cornerTimer
                interval: 1300
                onTriggered: fadeAnim.restart()
            }
            NumberAnimation {
                id: fadeAnim
                target: stage
                property: "opacity"
                from: 1
                to: 0
                duration: 180
                onFinished: {
                    win.visible = false;
                    stage.opacity = 1;
                    view.captureSource = null;
                    win.busy = false;
                }
            }
        }
    }
}
