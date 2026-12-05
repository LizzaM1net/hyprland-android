# Заглушки: libcanberra, libeis, libXcursor (загрузчик файлов без Xlib), libuuid, gbm. Исходники — scripts/stubs.
build_stubs() {
  pkgdir=$SCRIPTS/stubs cmake_cfg stubs && pkgdir=$SCRIPTS/stubs cmake_do stubs
}
