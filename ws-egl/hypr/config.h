/*
 * [hypr-android] Replacement for upstream's autotools-generated config.h.
 * Values can be overridden from the command line (-DDEFAULT_EGL_PLATFORM=...).
 */
#ifndef HYPR_HYBRIS_CONFIG_H
#define HYPR_HYBRIS_CONFIG_H

#ifndef DEFAULT_EGL_PLATFORM
#define DEFAULT_EGL_PLATFORM "wayland"
#endif

#ifndef PKGLIBDIR
#define PKGLIBDIR "/data/local/tmp/hypr/lib"
#endif

#endif
