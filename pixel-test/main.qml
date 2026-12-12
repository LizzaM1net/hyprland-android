// pixel-test — UI поверх физической текстуры.
// Image растянут на всё окно (логические пиксели); источник — QImage
// физического размера панели через image://px (1 тексель = 1 пиксель панели,
// smooth:false → GL_NEAREST, без подмеса на границах текселей).
// Вся интерактивная графика (кнопки, координаты) НЕ входит в текстуру —
// только чёрный фон + белый активный пиксель + зелёные метки строк.
import QtQuick

Item {
    id: root
    clip: true

    Image {
        id: tex
        anchors.fill: parent
        source: "image://px/v" + Tex.version
        cache: false
        smooth: false
        fillMode: Image.Stretch
        onWidthChanged: Tex.ensureSize(width, height)
        onHeightChanged: Tex.ensureSize(width, height)
        Component.onCompleted: Tex.ensureSize(width, height)
    }

    // координаты активного пикселя — в центре экрана
    Column {
        anchors.centerIn: parent
        spacing: 12

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "x: " + Tex.px + "   y: " + Tex.py
            color: "#ECEFF1"
            font.pixelSize: 64
            font.weight: Font.Bold
            font.family: "Roboto"
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: Tex.info
            color: "#78909C"
            font.pixelSize: 20
            font.family: "Roboto"
        }
    }

    // 5 кнопок внизу: toggle меток, undo на всю ширину; ниже — ← DONE →
    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        ScanButton {
            width: parent.width
            height: 52
            fontPx: 26
            baseColor: "#263238"
            label: Tex.showMarks ? "Hide finished lines" : "Show finished lines"
            onActivated: Tex.setShowMarks(!Tex.showMarks)
        }

        Item { width: 1; height: 4 }

        ScanButton {
            width: parent.width
            height: 96
            label: "↑"
            onActivated: Tex.undo()
        }

        Item { width: 1; height: 4 }

        Row {
            width: parent.width

            ScanButton {
                width: parent.width / 3
                height: 96
                label: "←"
                holdRepeat: true
                onActivated: Tex.moveLeft()
            }
            ScanButton {
                width: parent.width / 3
                height: 96
                label: "DONE"
                baseColor: "#2E7D32"
                onActivated: Tex.done()
            }
            ScanButton {
                width: parent.width / 3
                height: 96
                label: "→"
                holdRepeat: true
                onActivated: Tex.moveRight()
            }
        }
    }

    // Кнопка с автоповтором при удержании (для ←/→ — скан строки длинный)
    component ScanButton: Rectangle {
        id: btn

        property string label: ""
        property color baseColor: "#37474F"
        property bool holdRepeat: false
        property int fontPx: 0 // 0 = авто: длинные надписи мельче
        signal activated()

        color: ma.pressed ? Qt.darker(baseColor, 1.4) : baseColor
        border.color: ma.pressed ? "#B0BEC5" : "#607D8B"
        border.width: 1

        Text {
            anchors.centerIn: parent
            text: btn.label
            color: "#FFFFFF"
            font.pixelSize: btn.fontPx > 0 ? btn.fontPx : (btn.label.length > 1 ? 30 : 44)
            font.weight: Font.DemiBold
            font.family: "Roboto"
        }

        MouseArea {
            id: ma

            function stopRepeat() {
                repDelay.stop()
                repFast.stop()
            }

            anchors.fill: parent
            onPressed: {
                btn.activated()
                if (btn.holdRepeat)
                    repDelay.start()
            }
            onReleased: stopRepeat()
            onCanceled: stopRepeat()
        }

        Timer {
            id: repDelay
            interval: 380
            onTriggered: repFast.start()
        }

        Timer {
            id: repFast
            interval: 45
            repeat: true
            onTriggered: btn.activated()
        }
    }
}
