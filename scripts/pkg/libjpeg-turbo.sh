# libjpeg-turbo — JPEG (hyprgraphics: обои/курсоры). Общая, с NEON-SIMD; без Java и фаззеров.
build_libjpeg_turbo() {
  cmake_cfg libjpeg-turbo -DENABLE_SHARED=ON -DENABLE_STATIC=OFF -DWITH_SIMD=ON -DWITH_JAVA=OFF -DWITH_FUZZER=OFF \
      -DWITH_ARITH_DEC=ON -DWITH_ARITH_ENC=ON -DWITH_TURBOJPEG=ON -DFORCE_32BIT=OFF -DWITH_MEM_SRCDST=ON \
    && cmake_do libjpeg-turbo
}
