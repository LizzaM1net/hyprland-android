# glaze — JSON для Hyprland (только заголовки; иначе Hyprland качает его FetchContent'ом)
build_glaze() {
  cmake_cfg glaze -Dglaze_DEVELOPER_MODE=OFF -DBUILD_TESTING=OFF -Dglaze_BUILD_EXAMPLES=OFF -Dglaze_ENABLE_REFLECTION26=OFF -Dglaze_ENABLE_SSL=OFF \
    && cmake_do glaze
}
