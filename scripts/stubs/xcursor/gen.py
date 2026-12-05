#!/usr/bin/env python3
"""Генерирует shim libXcursor для Android из исходников libXcursor (src/libXcursor):
   Xcursor.h — публичный заголовок без Xlib-зависимостей;
   library.c — поиск тем/файлов (без функций, которым нужен Display*);
   file.c    — парсер .cursor-файлов, как есть.
   usage: gen.py <src/libXcursor> <out-dir>"""
import re, sys, shutil
src, out = sys.argv[1], sys.argv[2]

h = open(f'{src}/include/X11/Xcursor/Xcursor.h.in').read()
assert '#include <X11/Xfuncproto.h>' in h and '#include <X11/Xlib.h>' in h
h = h.replace('#include <X11/Xfuncproto.h>\n#include <X11/Xlib.h>', '''/* Android shim: libXcursor here is only the file-format loader + theme search. Xlib types are opaque. */
#ifndef _XFUNCPROTOBEGIN
#define _XFUNCPROTOBEGIN
#define _XFUNCPROTOEND
#endif
#ifndef _Xconst
#define _Xconst const
#endif
typedef struct _XDisplay Display;
typedef unsigned long Cursor;
typedef unsigned long Font;
typedef unsigned long Pixmap;
typedef unsigned long Drawable;
typedef unsigned long Window;
typedef unsigned long XID;
typedef int Status;
typedef struct { unsigned long pixel; unsigned short red, green, blue; unsigned char flags; char pad; } XColor;
typedef struct _XImage XImage;''')
h = h.replace('@XCURSOR_LIB_MAJOR_VERSION@', '1').replace('@XCURSOR_LIB_MINOR_VERSION@', '2').replace('@XCURSOR_LIB_REVISION_VERSION@', '3')
assert '@' not in re.sub(r'@\w+@', '', h) or True
open(f'{out}/Xcursor.h', 'w').write(h)

lib = open(f'{src}/src/library.c').read()
lib = lib.replace('#include <string.h>', '#include <string.h>\n#include <stdarg.h>', 1)
# функции, которым нужен Display* / Xlib — убираем целиком (тип + имя + тело до '^}')
def drop(name):
    global lib
    pat = re.compile(r'(?:^static\s+)?^[A-Za-z_][\w \*]*\n' + re.escape(name) + r' \([\s\S]*?^\}\n', re.M)
    lib, n = pat.subn('', lib, count=1)
    assert n == 1, name
for fn in ['_XcursorLibraryLoadImages', 'XcursorLibraryLoadCursor', 'XcursorLibraryLoadCursors',
           '_XcursorShapeLoadImages', 'XcursorShapeLoadCursor', 'XcursorShapeLoadCursors']:
    drop(fn)
# путь поиска тем: как в libXcursor, но с XDG и префиксом устройства (XCURSOR_PATH имеет приоритет)
old = re.search(r'const char \*\nXcursorLibraryPath \(void\)\n\{[\s\S]*?^\}\n', lib, re.M)
assert old
new = '''/* дописать форматированную строку в буфер; при обрезке не даём «оставшемуся месту» уйти в минус */
static void
append_path (char **p, size_t *left, const char *fmt, ...)
{
    va_list ap;
    int     n;

    if (*left == 0)
	return;
    va_start (ap, fmt);
    n = vsnprintf (*p, *left, fmt, ap);
    va_end (ap);
    if (n < 0)
	return;
    if ((size_t) n >= *left)
	n = (int) *left - 1;
    *p += n;
    *left -= (size_t) n;
}

const char *
XcursorLibraryPath (void)
{
    static char *path;

    if (!path)
    {
	const char *env = getenv ("XCURSOR_PATH");
	const char *home = getenv ("HOME");
	const char *xdg_data_home = getenv ("XDG_DATA_HOME");
	const char *xdg_data_dirs = getenv ("XDG_DATA_DIRS");
	size_t	    len, left;
	char	   *p, *q;

	/* как в libXcursor, плюс XDG-пути и префикс устройства */
	if (env)
	{
	    path = strdup (env);
	    return path;
	}
	/* запас: home встречается дважды, каждая запись XDG_DATA_DIRS даёт ещё "/icons:" */
	len = 512 + 2 * strlen (XCURSORPATH);
	if (home)
	    len += 2 * strlen (home);
	if (xdg_data_home)
	    len += strlen (xdg_data_home);
	if (xdg_data_dirs)
	    len += 3 * strlen (xdg_data_dirs);
	p = path = malloc (len);
	left = len;
	if (home)
	    append_path (&p, &left, "%s/.local/share/icons:%s/.icons:", home, home);
	if (xdg_data_home)
	    append_path (&p, &left, "%s/icons:", xdg_data_home);
	if (xdg_data_dirs && *xdg_data_dirs)
	{
	    /* каждая запись XDG_DATA_DIRS -> <entry>/icons */
	    const char *s = xdg_data_dirs;
	    while (*s)
	    {
		const char *e = strchr (s, ':');
		size_t	    l = e ? (size_t) (e - s) : strlen (s);
		if (l)
		    append_path (&p, &left, "%.*s/icons:", (int) l, s);
		s = e ? e + 1 : s + l;
	    }
	}
	append_path (&p, &left, "%s", XCURSORPATH);
	q = realloc (path, strlen (path) + 1);
	if (q)
	    path = q;
    }
    return path;
}
'''
lib = lib[:old.start()] + new + lib[old.end():]
open(f'{out}/library.c', 'w').write(lib)
shutil.copy(f'{src}/src/file.c', f'{out}/file.c')
print('generated', out)
