// powermenu — power-меню сессии на quickshell (../src/quickshell), эквивалент старого hypr-menu.
// Один слой layer-shell (overlay, fullscreen) с тёмным скримом и вертикальным стеком кнопок.
// Действия — Quickshell.execDetached (ex-session.cpp); своих C++/QML-плагинов нет вообще.
//
// Рендер тот же, что у hypr-menu: Qt Quick → RHI/OpenGL → стоковый wayland-egl QPA →
// ws-egl → AHardwareBuffer → linux-dmabuf → Hyprland.
// Размеры — АБСОЛЮТНЫЕ логические пиксели (fullscreen 420×935 при scale 3.2 композитора;
// Qt сам умножает на DPR при создании буфера).
import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Io

ShellRoot {
    id: root

    // размеры старого main.qml — проверены на панели, не менять без скрина
    readonly property int btnH: 52
    readonly property int btnW: 302
    readonly property int fontLbl: 16
    readonly property int fontIcon: 20
    readonly property int btnRadius: 13

    // действия сессии — всё через встроенную IPC: Quickshell.Hyprland.dispatch → сокет Hyprland →
    // lua-диспетчер (CLI-дубль: qs -p <config> ipc call powermenu <fn>, см. IpcHandler ниже).
    // exit — штатный конец сессии; reboot/shutdown — hl.dsp.exec_cmd: композитор выполнит
    // setprop от root. Quickshell.execDetached тут НЕ работает (QProcess::startDetached молча
    // фейлится на bionic — проверено ipc-ping'ом), поэтому process'ы не используем вовсе.
    function exitToAndroid() {
        console.log("powermenu: exitToAndroid — dispatch hl.dsp.exit() (штатный конец сессии Hyprland)");
        // IPC "dispatch <X>" в lua-Hyprland оборачивается в hl.dispatch(<X>) — нужен
        // конструктор диспетчера; стоковый "exit" без скобок даёт Lua-ошибку (см. hyprland.log)
        Hyprland.dispatch("hl.dsp.exit()");
        // уходим сами, пока сокет жив; лаунчер (hyprland.sh trap) вернёт Android-стек
        Qt.quit();
    }
    function reboot() {
        console.log("powermenu: reboot (dispatch exec_cmd → setprop sys.powerctl reboot)");
        Hyprland.dispatch('hl.dsp.exec_cmd("setprop sys.powerctl reboot")');
    }
    function powerOff() {
        console.log("powermenu: powerOff (dispatch exec_cmd → setprop sys.powerctl shutdown)");
        Hyprland.dispatch('hl.dsp.exec_cmd("setprop sys.powerctl shutdown")');
    }
    function cancel() {
        console.log("powermenu: cancel (тап мимо кнопок / Отмена)");
        Qt.quit();
    }

    // встроенная IPC quickshell: действия дёргаются без UI —
    //   qs -p /data/local/tmp/hypr/powermenu ipc call powermenu <fn>
    // (годится и для биндов Hyprland вместо обёртки powermenu.sh)
    IpcHandler {
        target: "powermenu"

        function exit(): void {
            return root.exitToAndroid();
        }
        function reboot(): void {
            return root.reboot();
        }
        function powerOff(): void {
            return root.powerOff();
        }
        function dismiss(): void {
            return root.cancel();
        }
    }

    PanelWindow {
        id: win

        // весь экран, поверх всего: layer-shell → у окна нет рамок/скруглений композитора,
        // старое window-правило hypr-menu-noframe больше не нужно
        anchors {
            left: true
            right: true
            top: true
            bottom: true
        }
        color: "#12121E" // цвет скрима — до загрузки/фейда QML
        exclusionMode: ExclusionMode.Ignore // fullscreen-меню: exclusiveZone=-1, чужие зоны не учитываем

        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.namespace: "quickshell:powermenu"
        WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

        Item {
            id: content
            anchors.fill: parent

            // мягкое появление; задержка — пока размер/дробный масштаб окна устаканятся:
            // первые кадры после мапа уходят прозрачными (комозитор шлёт scale после мапа)
            opacity: 0
            Timer {
                interval: 120
                running: true
                onTriggered: fadeAnim.restart()
            }
            NumberAnimation {
                id: fadeAnim
                target: content
                property: "opacity"
                from: 0
                to: 1
                duration: 180
                easing.type: Easing.OutCubic
            }

            // тап мимо кнопок — закрыть меню
            MouseArea {
                anchors.fill: parent
                onClicked: root.cancel()
            }

            Column {
                anchors.centerIn: parent
                spacing: 17
                width: root.btnW

                MenuButton {
                    width: root.btnW; height: root.btnH
                    radius: root.btnRadius
                    icon: "📲"; label: "Выйти в Android"
                    note: "завершить Hyprland, вернуть систему"
                    iconBg: "#2E7D32"; onClicked: root.exitToAndroid()
                }
                MenuButton {
                    width: root.btnW; height: root.btnH
                    radius: root.btnRadius
                    icon: "♻️"; label: "Перезагрузка"
                    note: "reboot устройства"
                    iconBg: "#EF6C00"; onClicked: root.reboot()
                }
                MenuButton {
                    width: root.btnW; height: root.btnH
                    radius: root.btnRadius
                    icon: "📴"; label: "Выключение"
                    note: "power off устройства"
                    iconBg: "#C62828"; onClicked: root.powerOff()
                }
                MenuButton {
                    width: root.btnW; height: root.btnH
                    radius: root.btnRadius
                    icon: "✖️"; label: "Отмена"
                    note: ""
                    iconBg: "#455A64"; onClicked: root.cancel()
                }
            }

            component MenuButton: Rectangle {
                id: btn
                property string icon: ""
                property string label: ""
                property string note: ""
                property color iconBg: "#455A64"
                signal clicked()

                color: ma.pressed ? Qt.lighter("#1E1E2E", 1.6) : "#1E1E2E"
                border.color: ma.pressed ? "#5C6BC0" : "#3A3A54"
                border.width: 1

                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: parent.height * 0.35
                    spacing: parent.height * 0.3

                    Rectangle {
                        width: btn.height * 0.62
                        height: width
                        radius: width / 2
                        color: btn.iconBg
                        anchors.verticalCenter: parent.verticalCenter
                        Text {
                            anchors.centerIn: parent
                            text: btn.icon
                            font.pixelSize: root.fontIcon
                        }
                    }

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        Text {
                            text: btn.label
                            color: "#ECEFF4"
                            font.pixelSize: root.fontLbl
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: btn.note
                            color: "#9AA0B5"
                            font.pixelSize: root.fontLbl * 0.62
                            visible: btn.note.length > 0
                        }
                    }
                }

                MouseArea {
                    id: ma
                    anchors.fill: parent
                    onClicked: btn.clicked()
                }
            }
        }
    }
}
