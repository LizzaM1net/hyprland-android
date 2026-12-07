// powermenu — power-меню сессии на quickshell. Один layer-shell (overlay, fullscreen):
// тёмный скрим, стек кнопок (выход в Android / reboot / shutdown / отмена).
// Рендер: Qt Quick → wayland-egl QPA → ws-egl → dmabuf → Hyprland (см. README.md).
import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Io

ShellRoot {
    id: root

    // абсолютные логические пиксели, проверены на панели (fullscreen 420×935 @ scale 3.2)
    readonly property int btnH: 52
    readonly property int btnW: 302
    readonly property int fontLbl: 16
    readonly property int fontIcon: 20
    readonly property int btnRadius: 13

    // вся сессия — через IPC Hyprland: execDetached на bionic молча не работает (QProcess::startDetached)
    function exitToAndroid() {
        console.log("powermenu: exitToAndroid");
        Hyprland.dispatch("hl.dsp.exit()"); // IPC "dispatch <X>" тут оборачивается в hl.dispatch(<X>)
        Qt.quit(); // лаунчер по trap вернёт Android-стек
    }
    function reboot() {
        console.log("powermenu: reboot");
        Hyprland.dispatch('hl.dsp.exec_cmd("setprop sys.powerctl reboot")');
    }
    function powerOff() {
        console.log("powermenu: powerOff");
        Hyprland.dispatch('hl.dsp.exec_cmd("setprop sys.powerctl shutdown")');
    }
    function cancel() {
        console.log("powermenu: cancel");
        Qt.quit();
    }

    // CLI/бинды без UI: qs -p <config> ipc call powermenu <fn>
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

        anchors {
            left: true
            right: true
            top: true
            bottom: true
        }
        color: "#12121E"
        exclusionMode: ExclusionMode.Ignore

        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.namespace: "quickshell:powermenu"
        WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

        Item {
            id: content
            anchors.fill: parent

            // фейд после мапа: первые кадры прозрачны, пока не придёт дробный масштаб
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
