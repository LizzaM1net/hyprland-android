// statusbar — статусбар в android-стиле на quickshell: слева часы, справа мобильная сеть,
// wifi, аккумулятор. Постоянный layer-shell (top) со своей exclusive-zone.
// Геометрия (высота бара, вырез-«пилюля», радиус углов) — display.json, его снимает
// query-display.sh из dumpsys display живого Android; без файла — дефолты Pixel 10 Pro XL.
// Данные: sysfs/proc напрямую (FileView), сеть — dumpsys telephony.registry (Process,
// нужен живой system_server: в Hyprland-сессии zygote остановлен → иконка без уровня).
import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Io

ShellRoot {
    id: root

    // дефолты = Pixel 10 Pro XL (display.json, см. query-display.sh)
    property var geo: ({ barHeight: 62, cornerRadius: 48, cutoutCenterX: 210, cutoutWidth: 34 })
    // батарея: sysfs — то, что читает BatteryManager у оригинального статусбара
    property int batteryPct: 0
    property bool charging: false
    // wifi: уровень из /proc/net/wireless (dBm) → деления как у SystemUI; -1 = wifi off
    property int wifiLevel: -1
    // мобильная сеть: уровень 0–4 из telephony.registry (тот же, что у SystemUI)
    property int mobileLevel: -1
    property string mobileOperator: ""

    Component.onCompleted: {
        try {
            geo = JSON.parse(displayView.text());
        } catch (e) {}
        pollPower();
    }

    function pollPower() {
        if (displayView.loaded) {
            try {
                geo = JSON.parse(displayView.text());
            } catch (e) {}
        }
        batteryCap.reload();
        batteryStatus.reload();
        wifiProc.reload();
        batteryPct = parseInt(batteryCap.text()) || 0;
        charging = batteryStatus.text().indexOf("Charging") >= 0 || batteryStatus.text().indexOf("Full") >= 0;
        const m = wifiProc.text().match(/wlan0:\s*\d+\s+\S+\s+(-?\d+)/);
        if (!m) {
            wifiLevel = -1;
        } else {
            const dbm = parseInt(m[1]);
            wifiLevel = dbm >= -55 ? 4 : dbm >= -66 ? 3 : dbm >= -77 ? 2 : 1;
        }
    }

    FileView { id: displayView; path: "/data/local/tmp/hypr/statusbar/display.json" }
    FileView { id: batteryCap; path: "/sys/class/power_supply/battery/capacity" }
    FileView { id: batteryStatus; path: "/sys/class/power_supply/battery/status" }
    FileView { id: wifiProc; path: "/proc/net/wireless" }

    Timer {
        interval: 5000
        running: true
        repeat: true
        onTriggered: root.pollPower()
    }

    // сеть — Android-сервис (telephony.registry), опрос раз в 10 с
    Timer {
        interval: 10000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: regQuery.exec(["/system/bin/sh", "-c",
            "dumpsys telephony.registry 2>/dev/null | head -c 20000"])
    }
    Process {
        id: regQuery
        stdout: StdioCollector {
            onStreamFinished: {
                const t = this.text;
                if (!t) {
                    root.mobileLevel = -1;
                    root.mobileOperator = "";
                    return;
                }
                const inSvc = /mVoiceRegState=0\(IN_SERVICE\)/.test(t);
                const ss = t.match(/mSignalStrength=SignalStrength:[\s\S]*?primary=CellSignalStrength(\w+)[\s\S]*?level=(\d) parametersUseForLevel/);
                root.mobileLevel = inSvc && ss ? parseInt(ss[2]) : 0;
                const op = t.match(/mOperatorAlphaLong=([^,\n}]*)/);
                root.mobileOperator = inSvc && op ? op[1] : "";
            }
        }
    }

    SystemClock { id: clock; precision: SystemClock.Minutes }

    PanelWindow {
        id: bar

        anchors { left: true; right: true; top: true }
        implicitHeight: root.geo.barHeight
        exclusionMode: ExclusionMode.Auto // окно под баром получит exclusive-zone
        color: "transparent"

        WlrLayershell.layer: WlrLayer.Top
        WlrLayershell.namespace: "quickshell:statusbar"

        Item {
            anchors.fill: parent

            Text {
                x: 14
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.formatDateTime(clock.date, "HH:mm")
                font.pixelSize: 15
                font.family: "Roboto"
                color: "#ECEFF4"
                font.weight: Font.Medium
            }

            Row {
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                SignalIcon { level: root.mobileLevel }
                WifiIcon { level: root.wifiLevel }
                BatteryIcon { percent: root.batteryPct; charging: root.charging }
            }
        }
    }

    // ▮ мобильная сеть: треугольник, залит по level 0–4 (как у SystemUI)
    component SignalIcon: Canvas {
        property int level: 0
        width: 16
        height: 16
        readonly property color lit: level < 0 ? "#4A4A5A" : "#ECEFF4"
        onLevelChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.reset();
            c.fillStyle = lit;
            c.beginPath();
            c.moveTo(1, 15);
            c.lineTo(15, 15);
            c.lineTo(15, 1);
            c.closePath();
            if (level > 0) {
                c.save();
                c.beginPath();
                c.rect(0, 16 * (1 - level / 4), 16, 16 * level / 4);
                c.clip();
                c.fill();
                c.restore();
            } else {
                c.globalAlpha = 0.4;
                c.fill();
            }
        }
    }

    // 📶 wifi: 3 дуги + точка, зажжено по уровню из /proc/net/wireless
    component WifiIcon: Canvas {
        property int level: 0
        width: 16
        height: 14
        visible: level >= 0
        onLevelChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.reset();
            c.lineWidth = 2;
            c.lineCap = "round";
            const a0 = Math.PI * 1.25, a1 = Math.PI * 1.75;
            for (let i = 0; i < 3; i++) {
                c.strokeStyle = level >= i + 1 ? "#ECEFF4" : "#4A4A5A";
                c.beginPath();
                c.arc(8, 14, 3 + i * 4, a0, a1);
                c.stroke();
            }
            c.fillStyle = level >= 1 ? "#ECEFF4" : "#4A4A5A";
            c.beginPath();
            c.arc(8, 12.5, 1.5, 0, 7);
            c.fill();
        }
    }

    // 🔋 аккумулятор: outline + заливка по проценту, молния при зарядке
    component BatteryIcon: Item {
        property real percent: 0
        property bool charging: false
        width: 25
        height: 13
        onPercentChanged: cv.requestPaint()
        onChargingChanged: cv.requestPaint()
        Canvas {
            id: cv
            anchors.fill: parent
            onPaint: {
                const c = getContext("2d");
                c.reset();
                c.strokeStyle = "#9AA0B5";
                c.lineWidth = 1.5;
                rr(c, 0.75, 0.75, 20, 11.5, 2.5);
                c.stroke();
                c.fillStyle = "#9AA0B5";
                c.fillRect(21.5, 4, 2.5, 5);
                const w = Math.max(2, 17 * percent / 100);
                c.fillStyle = charging ? "#7BD58C" : percent < 15 ? "#E57373" : percent < 40 ? "#FFB74D" : "#ECEFF4";
                rr(c, 2.5, 2.5, w, 8, 1.5);
                c.fill();
                if (charging) {
                    c.fillStyle = "#1E1E2E";
                    c.beginPath();
                    c.moveTo(12, 2.5);
                    c.lineTo(8.5, 7.5);
                    c.lineTo(10.5, 7.5);
                    c.lineTo(9.5, 10.5);
                    c.lineTo(13, 6);
                    c.lineTo(11, 6);
                    c.closePath();
                    c.fill();
                }
            }

            // в Qt-канвасе нет roundRect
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
