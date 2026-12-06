#!/bin/sh
# Probe which AHardwareBuffer / GLES / KMS formats this device actually supports.
# Does not need Hyprland. Uses vendor EGL (system libEGL).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(dirname "$HERE")"
BUILD="$REPO/build/ws-egl"
R=/data/local/tmp/hypr
LOG="$REPO/logs/device/ahb-formats.log"

adb get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено"; exit 1; }

[ -x "$BUILD/ahb-formats" ] || {
    echo "==> build ahb-formats"
    sh "$HERE/build.sh"
}

echo "==> deploy ahb-formats -> $R/bin/"
adb push "$BUILD/ahb-formats" /tmp/ahb-formats >/dev/null
adb shell "su -c 'mkdir -p $R/bin && cp /tmp/ahb-formats $R/bin/ahb-formats && chmod 755 $R/bin/ahb-formats'"

echo "==> run ahb-formats"
mkdir -p "$(dirname "$LOG")"
adb shell "su -c 'LD_LIBRARY_PATH=$R/lib $R/bin/ahb-formats'" | tee "$LOG"
echo
echo "log: $LOG"
