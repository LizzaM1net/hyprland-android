# hyprutils — базовые утилиты Hypr* (C++26). Патч: Android = Linux для event-loop (epoll).
build_hyprutils() {
  cmake_cfg hyprutils && cmake_do hyprutils
}
