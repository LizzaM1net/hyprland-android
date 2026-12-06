#!/system/bin/sh
# Страховка: вернуть графический стек Android, если Hyprland умер, не вернув его.
#   adb shell "su -c 'sh /data/local/tmp/hypr/restore.sh'"
pkill -TERM -x start-hyprland 2>/dev/null
pkill -TERM -x Hyprland 2>/dev/null
sleep 0.3
pkill -KILL -x start-hyprland 2>/dev/null
pkill -KILL -x Hyprland 2>/dev/null
for s in vendor.hwcomposer-3 surfaceflinger zygote zygote_next; do
    try=0
    while [ "$(getprop init.svc.$s)" != "running" ] && [ $try -lt 10 ]; do
        setprop ctl.start "$s"
        i=0
        while [ "$(getprop init.svc.$s)" != "running" ] && [ $i -lt 40 ]; do sleep 0.05; i=$((i+1)); done
        try=$((try+1))
    done
    echo "$s: $(getprop init.svc.$s)"
done
input keyevent KEYCODE_WAKEUP
