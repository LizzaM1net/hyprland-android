# hyprland-guiutils — hyprland-dialog и прочие диалоги (hyprtoolkit). Hyprland ищет бинарь в PATH.
# Патч: не добавлять корень в include path (VERSION vs <version> на APFS). -lpthread — заглушка stubs.
build_hyprland_guiutils() {
  cmake_cfg hyprland-guiutils && cmake_do hyprland-guiutils
}
