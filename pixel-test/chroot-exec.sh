#!/system/bin/sh
# Run a script inside the glibc chroot: sh chroot-exec.sh <script-in-tmp>
chroot /data/local/tmp/rootfs /bin/bash -lc 'export PATH=/usr/local/bin:/usr/bin:/bin; bash /tmp/'"$1"''
