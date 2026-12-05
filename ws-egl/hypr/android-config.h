/*
 * [hypr-android] Replacement for the android-headers <android-config.h>.
 * We target current Android (bionic); the version gates in the vendored
 * code only enable the libsync fence paths, which we want.
 */
#ifndef HYPR_ANDROID_CONFIG_H
#define HYPR_ANDROID_CONFIG_H

#define ANDROID_VERSION_MAJOR 9
#define ANDROID_VERSION_MINOR 0

#endif
