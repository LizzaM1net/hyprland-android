#!/system/bin/sh
HY=$(pgrep -x Hyprland | head -1)
chroot /data/local/tmp/rootfs /usr/bin/nsenter -t "$HY" -m /bin/sh -c '
chroot /data/local/tmp/rootfs /bin/bash -lc "sh /usr/share/hypr/shell/shell.sh screenshot" 2>&1 | tail -2
'
sleep 4
grep "screenshot:" /data/local/tmp/rootfs/usr/share/hypr/shell/shell.log | tail -1
ls -t /data/media/0/Pictures/Screenshots/ | head -1
