# hyprland-guiutils — hyprland-dialog и прочие диалоги (hyprtoolkit). Hyprland ищет бинарь в PATH.
build_hyprland_guiutils() {
  cmake_cfg hyprland-guiutils && cmake_do hyprland-guiutils
}
