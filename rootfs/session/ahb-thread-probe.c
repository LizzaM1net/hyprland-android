/* ahb-thread-probe v3: validate the bionic-TLS-slot installer.
 *
 * bionic libc reads errno via: tp = tpidr_el0; blk = *(tp+8); return blk+0x308.
 * On glibc threads tp+8 is an unused (zero) glibc TLS word → NULL+0x308 → SEGV.
 * Fix candidate: allocate the block and install the pointer at tp+8 ourselves,
 * per thread, before bionic code runs on it. This probe checks that (a) the
 * write does not break glibc on the thread and (b) real bionic __errno then works.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <hybris/common/binding.h>
#include <android/hardware_buffer.h>

static void *get_tp(void)
{
	void *tp;
	__asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
	return tp;
}

/* bionic Q errno block: __errno() returns bionic_tls + 0x308; block + slot is
 * referenced from TLS slot 1 (tp+8). 0x1000 is generously larger than 0x308. */
static void bionic_tls_install(void)
{
	void **slot = (void **)((char *)get_tp() + 8);
	if (*slot == NULL)
		*slot = calloc(1, 0x1000);
}

static void glibc_hammer(const char *tag)
{
	char buf[64];
	for (int i = 0; i < 200; i++) {
		snprintf(buf, sizeof(buf), "%d-%s-%f", i, tag, i / 3.0);
		double v = strtod(buf + 2, NULL);
		if (v < 0)
			printf("impossible\n");
	}
	void *p = malloc(4096);
	p = realloc(p, 8192);
	free(p);
	clock_gettime(CLOCK_MONOTONIC, &((struct timespec){0}));
}

static void *worker(void *arg)
{
	printf("[secondary] tp=%p slot1(before)=%p\n", get_tp(),
	       *(void **)((char *)get_tp() + 8));

	bionic_tls_install();
	printf("[secondary] slot1(after)=%p — glibc hammer\n",
	       *(void **)((char *)get_tp() + 8));
	glibc_hammer("secondary");
	printf("[secondary] glibc alive after install\n");

	/* real bionic __errno via the android linker */
	void *h = android_dlopen("libnativewindow.so", 2 /* RTLD_NOW */);
	void *(*berrno)(void) = (void *(*)(void))android_dlsym(h, "__errno");
	if (!berrno) {
		printf("[secondary] no bionic __errno symbol\n");
		return NULL;
	}
	int *e = (int *)berrno();
	printf("[secondary] bionic __errno = %p, read/write: %d -> ", e, *e);
	*e = 42;
	printf("write ok (%d)\n", *e);

	/* now the real workload on this thread */
	AHardwareBuffer_Desc d = {
		.width = 1680, .height = 248, .layers = 1,
		.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM,
		.usage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT |
			 AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE,
	};
	AHardwareBuffer *hb = NULL;
	int rc = AHardwareBuffer_allocate(&d, &hb);
	printf("[secondary] AHB_allocate rc=%d hb=%p\n", rc, hb);
	if (hb)
		AHardwareBuffer_release(hb);
	return NULL;
}

int main(void)
{
	printf("[main] tp=%p slot1=%p\n", get_tp(), *(void **)((char *)get_tp() + 8));
	bionic_tls_install();
	glibc_hammer("main");
	printf("[main] glibc alive after install\n");

	pthread_t t;
	pthread_create(&t, NULL, worker, NULL);
	pthread_join(t, NULL);
	printf("done\n");
	return 0;
}
