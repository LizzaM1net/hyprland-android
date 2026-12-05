/*
 * [hypr-android] Tiny backend for upstream common/logging.h. Compiled into
 * both the EGL wrapper and the wayland ws module (state is per-library,
 * which is fine: nothing toggles the level at runtime). Output is opt-in
 * via HYPR_WS_LOG=1 to keep device logs quiet by default.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <logging.h>

static enum hybris_log_level _log_level = HYBRIS_LOG_INFO;

pthread_mutex_t hybris_logging_mutex = PTHREAD_MUTEX_INITIALIZER;
FILE *hybris_logging_target = NULL;

extern "C" {

int hybris_should_log(enum hybris_log_level level)
{
    if (hybris_logging_target == NULL) {
        /* [hypr-android] HYPR_WS_LOG: 0/не задано = тихо; 1|debug = всё (TRACE);
         * warn/info — соответствующий уровень */
        const char *t = getenv("HYPR_WS_LOG");
        if (t && strcmp(t, "0") != 0) {
            hybris_logging_target = stderr;
            if (strcmp(t, "warn") == 0)
                _log_level = HYBRIS_LOG_WARN;
            else if (strcmp(t, "info") == 0)
                _log_level = HYBRIS_LOG_INFO;
            else
                _log_level = HYBRIS_LOG_DEBUG; /* "1", "debug" */
        }
    }
    if (hybris_logging_target == NULL)
        return 0;
    return level >= _log_level;
}

void hybris_set_log_level(enum hybris_log_level level)
{
    _log_level = level;
}

void *hybris_get_thread_id()
{
    return (void *) pthread_self();
}

double hybris_get_thread_time()
{
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

enum hybris_log_format hybris_logging_format()
{
    return HYBRIS_LOG_FORMAT_NORMAL;
}

int hybris_should_trace(const char *module, const char *tracepoint)
{
    (void) module;
    (void) tracepoint;
    return 0;
}

} /* extern "C" */
