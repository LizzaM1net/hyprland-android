# tomlplusplus — TOML для hyprcursor (только заголовки + cmake-config)
build_tomlplusplus() {
  cmake_cfg tomlplusplus -Dtomlplusplus_REGENERATE=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DBUILD_FUZZER=OFF \
    && cmake_do tomlplusplus
}
