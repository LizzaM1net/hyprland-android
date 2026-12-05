// hypr-menu — меню сессии в стиле long-press power menu Android (Pixel):
// тёмный скрим на весь экран, вертикальный стек крупных скруглённых кнопок с иконками.
// Root — Item; размеры в АБСОЛЮТНЫХ логических пикселях (fullscreen 420×935 при
// scale 3.2 композитора; Qt сам умножает на DPR при создании буфера).
import QtQuick

Item {
    id: root

    readonly property int btnH: 52
    readonly property int btnW: 302
    readonly property int fontLbl: 16
    readonly property int fontIcon: 20
    readonly property int radius: 13

    // тёмный скрим (непрозрачный: wayland-клиент без альфы надёжнее)
    Rectangle {
        anchors.fill: parent
        color: "#12121E"
    }

    // мягкое появление; запускает приложение (show()) — когда размер и масштаб окна устаканились:
    // композитор присылает дробный масштаб только после мапа, и первые кадры уходят прозрачными
    opacity: 0
    function show() {
        console.log("hypr-menu: show() — запуск появления")
        fadeAnim.restart()
    }

    NumberAnimation {
        id: fadeAnim
        target: root
        property: "opacity"
        from: 0; to: 1
        duration: 180
        easing.type: Easing.OutCubic
    }

    // тап мимо кнопок — закрыть меню
    MouseArea {
        anchors.fill: parent
        onClicked: Qt.quit()
    }

    Column {
        anchors.centerIn: parent
        spacing: 17
        width: root.btnW

        MenuButton {
            width: root.btnW; height: root.btnH
            radius: root.radius
            icon: "📲"; label: "Выйти в Android"
            note: "завершить Hyprland, вернуть систему"
            iconBg: "#2E7D32"; onClicked: Session.exitToAndroid()
        }
        MenuButton {
            width: root.btnW; height: root.btnH
            radius: root.radius
            icon: "♻️"; label: "Перезагрузка"
            note: "reboot устройства"
            iconBg: "#EF6C00"; onClicked: Session.reboot()
        }
        MenuButton {
            width: root.btnW; height: root.btnH
            radius: root.radius
            icon: "📴"; label: "Выключение"
            note: "power off устройства"
            iconBg: "#C62828"; onClicked: Session.powerOff()
        }
        MenuButton {
            width: root.btnW; height: root.btnH
            radius: root.radius
            icon: "✖️"; label: "Отмена"
            note: ""
            iconBg: "#455A64"; onClicked: Qt.quit()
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
