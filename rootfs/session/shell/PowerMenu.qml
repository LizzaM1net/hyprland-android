// Power-меню сессии: layer-shell overlay на весь экран.
// Тёмный скрим, стек кнопок (выход в Android / reboot / shutdown / отмена).
// Окно есть только пока ShellRoot.menuOpen: отмена прячет его, процесс оболочки жив.
import QtQuick
import Quickshell
import Quickshell.Wayland

PanelWindow {
    id: menu

    required property var controller

    // абсолютные логические пиксели, проверены на панели (fullscreen 420×935 @ scale 3.2)
    readonly property int btnH: 52
    readonly property int btnW: 302
    readonly property int fontLbl: 16
    readonly property int fontIcon: 20
    readonly property int btnRadius: 13

    visible: controller.menuOpen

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

    onVisibleChanged: {
        if (!visible)
            return;
        content.opacity = 0;
        fadeTimer.restart();
    }

    Item {
        id: content
        anchors.fill: parent
        opacity: 0

        // фейд после мапа: первые кадры прозрачны, пока не придёт дробный масштаб
        Timer {
            id: fadeTimer
            interval: 120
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
            onClicked: menu.controller.hideMenu()
        }

        Column {
            anchors.centerIn: parent
            spacing: 17
            width: menu.btnW

            MenuButton {
                width: menu.btnW
                height: menu.btnH
                radius: menu.btnRadius
                icon: "📲"
                label: "Выйти в Android"
                note: "завершить Hyprland, вернуть систему"
                iconBg: "#2E7D32"
                onClicked: menu.controller.exitToAndroid()
            }
            MenuButton {
                width: menu.btnW
                height: menu.btnH
                radius: menu.btnRadius
                icon: "♻️"
                label: "Перезагрузка"
                note: "reboot устройства"
                iconBg: "#EF6C00"
                onClicked: menu.controller.reboot()
            }
            MenuButton {
                width: menu.btnW
                height: menu.btnH
                radius: menu.btnRadius
                icon: "📴"
                label: "Выключение"
                note: "power off устройства"
                iconBg: "#C62828"
                onClicked: menu.controller.powerOff()
            }
            MenuButton {
                width: menu.btnW
                height: menu.btnH
                radius: menu.btnRadius
                icon: "✖️"
                label: "Отмена"
                note: ""
                iconBg: "#455A64"
                onClicked: menu.controller.hideMenu()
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
                        font.pixelSize: menu.fontIcon
                    }
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    Text {
                        text: btn.label
                        color: "#ECEFF4"
                        font.pixelSize: menu.fontLbl
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: btn.note
                        color: "#9AA0B5"
                        font.pixelSize: menu.fontLbl * 0.62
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
