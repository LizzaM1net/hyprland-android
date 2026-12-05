# libliftoff — планирование плоскостей KMS (нужен aquamarine)
build_libliftoff() {
  meson_cfg libliftoff -Dwerror=false && meson_do libliftoff
}
