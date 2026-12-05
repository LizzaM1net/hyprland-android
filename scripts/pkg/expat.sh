# expat — XML-парсер (нужен fontconfig). В этом релизе только CMake, исходник в expat/expat.
build_expat() {
  pkgdir=expat/expat cmake_cfg expat -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF -DEXPAT_BUILD_TESTS=OFF \
      -DEXPAT_BUILD_DOCS=OFF -DEXPAT_BUILD_FUZZERS=OFF -DEXPAT_SHARED_LIBS=ON -DEXPAT_SYMBOL_VERSIONING=OFF \
    && cmake_do expat
}
