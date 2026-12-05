# libinput — обработка ввода (тач/указатель/клавиатуры) для aquamarine. Используется только path-бэкенд
# (устройства добавляет наш бэкенд aquamarine), поэтому udev-коллауты, утилиты и тесты не собираются
# (опция 'android', патч). libudev — наш шим из scripts/stubs (sysfs, без демона).
build_libinput() {
  meson_cfg libinput -Dandroid=true -Dlibwacom=false -Dmtdev=false -Dtests=false -Dinstall-tests=false \
      -Ddocumentation=false -Ddebug-gui=false -Dcoverity=false -Dlua-plugins=disabled -Dinternal-event-debugging=false \
    && meson_do libinput
}
