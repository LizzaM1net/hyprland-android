# Текст/графика: glib → freetype → harfbuzz → fontconfig → fribidi → cairo → pango, libpng, libjpeg-turbo, libwebp, libzip, lcms2

Статус потока «text/graphics» (bionic, arm64, NDK r29). Рецепты — `scripts/pkg/<pkg>.sh`, патчи — `scripts/patches/<pkg>.patch`.
Сборка: `JOBS=6 ./scripts/build.sh glib freetype harfbuzz fontconfig fribidi cairo pango libpng libjpeg-turbo libwebp libzip lcms2`
(порядок внутри команды не важен: рецепты сами докладывают недостающие зависимости, см. ниже).

## Решения

- **zlib из sysroot NDK.** У `libz.so` нет `.pc`, а meson-пакетам нужен `dependency('zlib')` (glib, freetype, cairo, harfbuzz),
  у `libpng.pc` — `Requires.private: zlib`. Рецепт `libpng` пишет в префикс `lib/pkgconfig/zlib.pc`-заглушку
  (только `Libs: -lz`, версия из `zlib.h` sysroot): заголовок и библиотеку clang берёт из sysroot сам.
  Если появится «настоящий» рецепт `zlib` — он просто перезапишет этот файл.
- **libpng собирается раньше freetype/cairo** (в ORDER он стоит позже cairo — это ошибка порядка):
  Hyprland вызывает `cairo_image_surface_create_from_png` (`Renderer.cpp`, `loadAsset`) — без PNG-бэкенда cairo не слинкуется.
  Поэтому рецепты `glib` (нужен zlib.pc), `freetype` и `cairo` в начале вызывают `build_libpng`, если `libpng.pc` ещё нет.
- **freetype с PNG + zlib** (`-Dpng=enabled -Dzlib=system`): системный шрифт эмодзи Android (`/system/fonts/NotoColorEmoji.ttf`)
  хранит растр в CBDT/PNG — без libpng FreeType не отдаёт эти глифы (вместо эмодзи будут «тофу»). Harfbuzz в freetype выключен (порядок сборки).
- **glib и субпроекты.** glib 2.90 *всегда* требует gvdb и libintl (`ENABLE_NLS` зашит, `ggettext.c` включает `<libintl.h>`).
  meson'у скачивать нельзя, поэтому рецепт сам кладёт в `src/glib/subprojects/`:
  - `gvdb` — ревизия из `gvdb.wrap` (сабмодуль; в shallow-клоне каталог пустой);
  - `proxy-libintl-0.5` — tarball из `proxy-libintl.wrap`, sha256 сверяется с `source_hash` из wrap'а.
    Это заглушка (`-DSTUB_ONLY`: gettext возвращает исходную строку). Собрана **статически** (`-Dproxy-libintl:default_library=static`)
    и вкомпилирована в `libglib-2.0.so`; `libintl.a` ставится в `lib/` (в `glib-2.0.pc` есть `-lintl`).
  Нужен доступ в сеть один раз (для чистого дерева).
- **Кросс-дополнение `build/glib.cross.ini`** (генерирует рецепт, передаётся вторым `--cross-file`): `have_c99_vsnprintf`,
  `have_c99_snprintf`, `have_unix98_printf`, `have_strlcpy`, `have_proc_self_cmdline` = true — bionic это умеет, а meson при
  кросс-сборке не может проверить запуском (иначе glib взял бы свой gnulib-printf вместо системного).
- **fontconfig — meson** (в 2.18.4 есть `meson.build`, а не только autotools). Каталоги шрифтов Android задаются явно
  (`-Ddefault-fonts-dirs`), т.к. в нашем кросс-файле `system = 'linux'`, а дефолты для android включаются только при `system = 'android'`.

## Состояние пакетов

| Пакет | Версия | Система | Статус | Примечания |
|---|---|---|---|---|
| glib | 2.90.2 | meson | ✅ | патчей не потребовалось; `glib-2.0 gobject-2.0 gio-2.0 gio-unix-2.0 gmodule-2.0 gthread-2.0 girepository-2.0` |
| libpng | 1.6.59 | cmake | ✅ | `libpng libpng16`; NEEDED libz/libm/libdl/libc |

## Открытые вопросы / риски времени выполнения

- (пока пусто)
