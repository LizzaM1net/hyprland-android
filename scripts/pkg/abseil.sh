# abseil-cpp — зависимость re2. Статически (re2 забирает нужное себе).
build_abseil() {
  pkgdir=abseil-cpp cmake_cfg abseil -DABSL_BUILD_TESTING=OFF -DABSL_USE_GOOGLETEST_HEAD=OFF -DABSL_ENABLE_INSTALL=ON \
      -DBUILD_SHARED_LIBS=OFF -DABSL_PROPAGATE_CXX_STD=ON -DCMAKE_CXX_STANDARD=17 \
    && pkgdir=abseil-cpp cmake_do abseil
}
