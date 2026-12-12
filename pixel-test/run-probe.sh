#!/bin/bash
set -x
cd /tmp
gcc -o egl-probe egl-probe.c -lEGL -lwayland-client 2>&1
echo "=== built ==="
for s in 1 2 3 4; do
  ./egl-probe "$s"; echo "exit=$?"
  echo
done

