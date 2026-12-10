# Единое окружение glibc-сессии Hyprland. Деплоится в /etc/profile.d/ —
# login-шеллы (chroot ... /bin/bash -l) получают его сами; launch.sh сурстит
# файл перед start-hyprland, чтобы композитор и его дети жили в том же окружении.
export HOME=/root
export XDG_CONFIG_HOME=/root/.config
export XDG_CACHE_HOME=/root/.cache
export XDG_RUNTIME_DIR=/run
# Android-PATH не годится: exec-once зовёт hyprpaper и shell.sh из rootfs.
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
export LD_LIBRARY_PATH=/usr/lib
# для клиентов не из композитора (adb-шелл): сокет /run/wayland-1
export WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-1}"

# libhybris: пути до Android-библиотек для HAL-звонков (bionic-линкер).
P=/system/lib64:/vendor/lib64:/vendor/lib64/egl:/vendor/lib64/hw:/odm/lib64
P="$P:/apex/com.android.runtime/lib64/bionic:/apex/com.android.runtime/lib64"
for d in /apex/com.android.*/lib64 /apex/com.google.*/lib64; do
	case "$d" in
	*@*) ;;
	*) P="$P:$d" ;;
	esac
done
export HYBRIS_ANDROID_SDK_VERSION=29
export HYBRIS_LD_LIBRARY_PATH="$P"
export HYBRIS_LD_DEBUG=0
# композитор: passthrough EGL_DEFAULT_DISPLAY (null ws). Клиентам не мешает —
# Qt/wayland-egl просит EGL_PLATFORM_WAYLAND явно.
export HYBRIS_EGLPLATFORM=null
# GLES-lookup в egl.c делает dlopen этого пути; glvnd-стабы дали бы рекурсию
# в GLdispatch. Несуществующий путь → падение в вендорный eglGetProcAddress (PowerVR).
export HYBRIS_LIBGLESV2=/nonexistent-gles
export __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_hypr.json
