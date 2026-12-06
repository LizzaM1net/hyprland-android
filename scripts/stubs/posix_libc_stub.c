/* bionic: clock_gettime, pthread_* and friends live in libc.
 * This empty TU exists so -lrt / -lpthread resolve at link time.
 * The archive is not copied to the device (deploy drops *.a). */
void hypr_android_posix_libc_stub(void) {}
