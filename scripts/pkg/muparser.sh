# muparser — парсер математических выражений (глобальные переменные/бинды Hyprland)
build_muparser() {
  cmake_cfg muparser -DBUILD_SHARED_LIBS=ON -DENABLE_SAMPLES=OFF -DENABLE_OPENMP=OFF -DENABLE_WIDE_CHAR=OFF \
    && cmake_do muparser
}
