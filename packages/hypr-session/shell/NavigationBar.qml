// Навигация внизу: лаунчер, домой, недавние. Пока только рисунок и нажатие.
// Постоянный layer-shell (bottom), прозрачный, со своей exclusive-zone.
import QtQuick
import Quickshell
import Quickshell.Wayland

PanelWindow {
    id: root

    // абсолютные логические пиксели под 420×935 @ scale 3.2
    readonly property int barHeight: 48
    readonly property color iconColor: "#ECEFF4"

    anchors {
        left: true
        right: true
        bottom: true
    }
    implicitHeight: barHeight
    exclusionMode: ExclusionMode.Auto
    color: "transparent"

    WlrLayershell.layer: WlrLayer.Top
    WlrLayershell.namespace: "quickshell:navigation"

    Item {
        anchors.fill: parent

        NavButton {
            x: 0
            width: parent.width / 3
            height: parent.height
            kind: "launcher"
        }
        NavButton {
            x: parent.width / 3
            width: parent.width / 3
            height: parent.height
            kind: "home"
        }
        NavButton {
            x: parent.width * 2 / 3
            width: parent.width / 3
            height: parent.height
            kind: "recents"
        }
    }

    component NavButton: Item {
        id: btn
        property string kind: "home"

        MouseArea {
            id: press
            anchors.fill: parent
        }

        Rectangle {
            visible: press.pressed
            width: 40
            height: 40
            radius: width / 2
            color: "#22FFFFFF"
            anchors.centerIn: parent
        }

        Canvas {
            id: icon
            anchors.centerIn: parent
            width: 24
            height: 24
            onPaint: {
                const c = getContext("2d");
                c.reset();
                c.strokeStyle = root.iconColor;
                c.fillStyle = root.iconColor;
                c.lineWidth = 2;
                c.lineJoin = "round";
                if (btn.kind === "launcher") {
                    const xs = [5, 12, 19];
                    for (let yi = 0; yi < 3; yi++) {
                        for (let xi = 0; xi < 3; xi++) {
                            c.beginPath();
                            c.arc(xs[xi], xs[yi], 1.7, 0, Math.PI * 2);
                            c.fill();
                        }
                    }
                } else if (btn.kind === "home") {
                    c.beginPath();
                    c.arc(12, 12, 7, 0, Math.PI * 2);
                    c.stroke();
                } else {
                    rr(c, 5, 5, 14, 14, 3);
                    c.stroke();
                }
            }

            function rr(c, x, y, w, h, r) {
                c.beginPath();
                c.moveTo(x + r, y);
                c.lineTo(x + w - r, y);
                c.quadraticCurveTo(x + w, y, x + w, y + r);
                c.lineTo(x + w, y + h - r);
                c.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
                c.lineTo(x + r, y + h);
                c.quadraticCurveTo(x, y + h, x, y + h - r);
                c.lineTo(x, y + r);
                c.quadraticCurveTo(x, y, x + r, y);
                c.closePath();
            }
        }
    }
}
