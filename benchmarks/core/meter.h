/* Private data shared through population.userdata in the sequential study. */
#include <stdint.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

typedef struct {
    double phase[7];
    uint64_t lookups, slots, shifts, removed, calls;
} k1_meter;

static double k1_ms(void)
{
#ifdef _WIN32
    LARGE_INTEGER tick, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&tick);
    return tick.QuadPart * 1000.0 / frequency.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
#endif
}
