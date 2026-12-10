#!/bin/sh
# Генерация glvnd dispatch-стабов (gen_egl_dispatch.py пишет в stdout).
# usage: glvnd-gen.sh header|source <outfile>
set -eu
mode="$1"
out="$2"
here="$(cd "$(dirname "$0")" && pwd)/upstream/egl/glvnd/generate"
exec python3 "$here/gen_egl_dispatch.py" "$mode" \
    "$here/egl.xml" "$here/egl_other.xml" "$here/egl_hybris.xml" > "$out"
