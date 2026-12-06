# hyprwire-scanner — ХОСТОВЫЙ генератор C++ из XML-протоколов hyprwire (нужен hyprpaper).
# pugixml — из Homebrew (host-pkg-config). Патч: VERSION при cmake -S scanner, include из ../include.
build_hyprwire_scanner() {
  pkgdir=hyprwire/scanner host_cmake_cfg hyprwire-scanner \
    && pkgdir=hyprwire/scanner host_cmake_do hyprwire-scanner
}
