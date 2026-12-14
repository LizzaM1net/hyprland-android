// Одна оболочка quickshell: статусбар, навигация, скриншот и power-меню.
// Бар и навигация всегда на экране. Меню — удержанием питания (shell.sh powermenu → IPC).
import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Io
import qs

ShellRoot {
    id: root

    property bool menuOpen: false

    function showMenu() {
        if (menuOpen)
            return;
        menuOpen = true;
    }
    function hideMenu() {
        menuOpen = false;
    }

    // вся сессия — через IPC Hyprland: execDetached на bionic молча не работает
    function exitToAndroid() {
        console.log("powermenu: exitToAndroid");
        Hyprland.dispatch("hl.dsp.exit()"); // IPC "dispatch <X>" оборачивается в hl.dispatch(<X>)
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

    // qs -p <config> ipc call shell <fn>
    IpcHandler {
        target: "shell"

        function powermenu(): void {
            root.showMenu();
        }
        function screenshot(): void {
            shots.shoot();
        }
        function dismiss(): void {
            root.hideMenu();
        }
        function exit(): void {
            root.exitToAndroid();
        }
        function reboot(): void {
            root.reboot();
        }
        function powerOff(): void {
            root.powerOff();
        }
    }

    StatusBar {}
    NavigationBar {}
    Screenshot {
        id: shots
    }
    PowerMenu {
        controller: root
    }
}
