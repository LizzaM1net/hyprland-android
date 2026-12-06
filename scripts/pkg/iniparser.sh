# iniparser — ini-файлы тем иконок (hyprtoolkit). Без тестов/примеров/docs.
build_iniparser() {
  cmake_cfg iniparser -DBUILD_TESTING=OFF -DBUILD_STATIC_LIBS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOCS=OFF \
    && cmake_do iniparser
}
