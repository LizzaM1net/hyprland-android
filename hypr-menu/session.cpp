#include "session.h"
#include <QProcess>

Session::Session(QObject* parent) : QObject(parent) {
    ;
}

void Session::exitToAndroid() {
    QProcess::startDetached("pkill", {"-TERM", "-x", "start-hyprland"});
    QProcess::startDetached("pkill", {"-TERM", "-x", "Hyprland"});
}

void Session::reboot() {
    QProcess::startDetached("setprop", {"sys.powerctl", "reboot"});
}

void Session::powerOff() {
    QProcess::startDetached("setprop", {"sys.powerctl", "shutdown"});
}
