# libseat (репозиторий seatd) — не входит в ORDER: Android-бэкенд aquamarine не использует libseat.
# Рецепт оставлен, если понадобится собрать вручную. Демона seatd и logind на устройстве нет:
# только builtin-бэкенд (просто открывает переданный путь устройства; мы и так root и DRM master).
build_seatd() {
  meson_cfg seatd -Dwerror=false -Dlibseat-logind=disabled -Dlibseat-seatd=disabled -Dlibseat-builtin=enabled \
      -Dserver=disabled -Dexamples=disabled -Dman-pages=disabled \
    && meson_do seatd
}
