/* Внутренний заголовок shim'а libXcursor для Android: без Xlib/Xrender/Xfixes. */
#ifndef _XCURSORINT_H_
#define _XCURSORINT_H_
#include "Xcursor.h"
#ifdef O_CLOEXEC
#define FOPEN_CLOEXEC "e"
#else
#define FOPEN_CLOEXEC ""
#endif

XcursorImage *
_XcursorFileLoadImage (FILE *file, int size, XcursorBool resize);
XcursorImages *
_XcursorXcFileLoadImages (XcursorFile *file, int size, XcursorBool resize);
XcursorImages *
_XcursorFileLoadImages (FILE *file, int size, XcursorBool resize);
XcursorImages *
_XcursorFilenameLoadImages (const char *file, int size, XcursorBool resize);

#define enterFunc(params) /* nothing */
#define traceOpts(params) /* nothing */
#define returnAddr(addr) return (addr)
#define returnCode(code) return (code)
#define returnLong(code) return (code)
#define returnUint(code) return (code)
#define returnVoid()     return
#define NonNull(p) ((p) != NULL ? (p) : "<null>")
#endif /* _XCURSORINT_H_ */
