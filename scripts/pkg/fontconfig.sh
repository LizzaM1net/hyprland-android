# fontconfig — подбор шрифтов (cairo-ft, pango). В 2.18.4 есть meson-сборка (не только autotools).
#  • Каталоги шрифтов задаём явно: в нашем кросс-файле system = 'linux', а android-дефолты fontconfig
#    (/system/fonts, /product/fonts — на Pixel 14+ это один каталог через симлинку + GoogleSans в подпапке)
#    включаются только при system = 'android'.
#  • sysconfdir — абсолютный /data/local/tmp/hypr/etc: вшитый FONTCONFIG_PATH/CONFIGDIR должен существовать на устройстве.
#  • Кэш при установке не строим (fc-cache — целевой бинар), тесты/доки/NLS/iconv/fontations(rust) выключены.
#  • Утилиты (fc-list, fc-match, fc-cache) собираем — пригодятся для диагностики на устройстве.
build_fontconfig() {
  meson_cfg fontconfig \
      -Ddoc=disabled -Dnls=disabled -Dtests=disabled -Dtests-bwrap=disabled -Dtests-external-fonts=disabled \
      -Dtools=enabled -Dcache-build=disabled -Diconv=disabled -Dxml-backend=expat -Dfontations=disabled \
      -Ddefault-fonts-dirs=/system/fonts,/product/fonts -Dadditional-fonts-dirs=no \
      -Dsysconfdir=/data/local/tmp/hypr/etc \
    && meson_do fontconfig
}
