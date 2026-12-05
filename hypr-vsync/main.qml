// Полноэкранный vsync-тест: диагональный градиент (45°) и перпендикулярная
// ему белая полоса (−45°). Горизонтальный tear на панели ломает полосу ступенькой.
import QtQuick

Item {
    id: root
    clip: true

    property real hue: 0
    readonly property real diag: Math.hypot(width, height) * 1.08
    readonly property real axis: Math.SQRT1_2 // cos/sin 45°

    FrameAnimation {
        running: true
        onTriggered: root.hue = (elapsedTime * 0.04) % 1.0
    }

    Rectangle {
        width: root.diag
        height: root.diag
        anchors.centerIn: parent
        rotation: 45
        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: Qt.hsla(root.hue, 0.85, 0.55, 1) }
            GradientStop { position: 0.5; color: Qt.hsla((root.hue + 0.33) % 1.0, 0.9, 0.45, 1) }
            GradientStop { position: 1.0; color: Qt.hsla((root.hue + 0.66) % 1.0, 0.85, 0.35, 1) }
        }
    }

    // Полоса ⊥ градиенту; едет вдоль градиента. Tear = горизонтальный излом.
    Rectangle {
        id: scan
        width: root.diag * 1.3
        height: 10
        color: "#FFFFFF"
        rotation: -45
        transformOrigin: Item.Center
        x: {
            const period = 2.4
            const t = (scanClock.elapsedTime % period) / period
            const cx = root.width / 2 + (t - 0.5) * root.diag * root.axis
            return cx - width / 2
        }
        y: {
            const period = 2.4
            const t = (scanClock.elapsedTime % period) / period
            const cy = root.height / 2 + (t - 0.5) * root.diag * root.axis
            return cy - height / 2
        }
        FrameAnimation {
            id: scanClock
            running: true
        }
    }

    Text {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 18
        text: "FPS  " + Fps.fps
        color: "#FFFFFF"
        style: Text.Outline
        styleColor: "#000000"
        font.pixelSize: 28
        font.weight: Font.Bold
        font.family: "Roboto"
    }

    Rectangle {
        id: exitBtn
        width: 160
        height: 52
        radius: 13
        color: ma.pressed ? "#7A3148" : "#C62828"
        border.color: ma.pressed ? "#EF9A9A" : "#E57373"
        border.width: 1
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 36

        Text {
            anchors.centerIn: parent
            text: "Выйти"
            color: "#FFFFFF"
            font.pixelSize: 18
            font.weight: Font.DemiBold
        }

        MouseArea {
            id: ma
            anchors.fill: parent
            onClicked: Qt.quit()
        }
    }
}
