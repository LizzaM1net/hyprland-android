# libdrm — userspace DRM/KMS (нужен aquamarine, libdisplay-info, libliftoff). Только ядро библиотеки:
# без вендорных драйверов, тестов, man-страниц и udev (на устройстве его нет). Под bionic meson сам собирает
# неверсионированный libdrm.so (как в AOSP).
build_libdrm() {
  meson_cfg libdrm -Dintel=disabled -Dradeon=disabled -Damdgpu=disabled -Dnouveau=disabled -Dvmwgfx=disabled \
      -Domap=disabled -Dexynos=disabled -Dfreedreno=disabled -Dtegra=disabled -Dvc4=disabled -Detnaviv=disabled \
      -Dcairo-tests=disabled -Dman-pages=disabled -Dvalgrind=disabled -Dtests=false -Dinstall-test-programs=false \
      -Dudev=false -Dfreedreno-kgsl=false \
    && meson_do libdrm
}
