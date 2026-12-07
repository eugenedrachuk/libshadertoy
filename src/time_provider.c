#include <assert.h>
#include <time.h>

float time_delta = 0.f;
static float prev_time = 0.f;

struct timespec g_initial_time;

void reset_time(void) {
    assert(clock_gettime(CLOCK_MONOTONIC, &g_initial_time) == 0);
    time_delta = 0.f;
    prev_time  = 0.f;
}

float get_time(void) {
    struct timespec now;
    assert(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (float)(now.tv_sec - g_initial_time.tv_sec) + (float)(now.tv_nsec - g_initial_time.tv_nsec) / 1e9f;
}

void tick_time_delta(void) {
    float now = get_time();
    time_delta = now - prev_time;
    prev_time = now;
}
