/* Private single-threaded allocator ledger. Exclude the prefix from payload bytes. */
#undef malloc
#undef calloc
#undef realloc
#undef free
#include <gaul.h>
#include <errno.h>

stats meter;
typedef union { size_t bytes; long double alignment; void *pointer; } prefix;

GAULFUNC stats *study_meter(void) { return &meter; }

void *tracked_realloc(void *ptr, size_t n)
{
    prefix *old = ptr ? (prefix *)ptr - 1 : NULL;
    int resizing = old != NULL;
    size_t before = old ? old->bytes : 0;
    prefix *p;
    if (meter.fail && !--meter.fail) {
        errno = ENOMEM;
        return NULL;
    }
    if (n > SIZE_MAX - sizeof(prefix)) return NULL;
    p = realloc(old, sizeof(prefix) + n);
    if (!p) return NULL;
    p->bytes = n;
    if (resizing) meter.reallocs++;
    else meter.allocs++;
    meter.requested += n;
    meter.live = meter.live - before + n;
    if (meter.live > meter.peak) meter.peak = meter.live;
    return p + 1;
}

void *tracked_malloc(size_t n) { return tracked_realloc(NULL, n); }

void *tracked_calloc(size_t count, size_t width)
{
    void *p;
    if (width && count > SIZE_MAX / width) return NULL;
    p = tracked_malloc(count * width);
    if (p) memset(p, 0, count * width);
    return p;
}

void tracked_free(void *ptr)
{
    if (ptr) {
        prefix *p = (prefix *)ptr - 1;
        meter.live -= p->bytes;
        meter.frees++;
        free(p);
    }
}
