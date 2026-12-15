/* Short runs for CTest only. Keep the original demonstration defaults. */
#ifndef GAUL_EXAMPLE_LIMITS_H
#define GAUL_EXAMPLE_LIMITS_H
#include <stdlib.h>
#define EXAMPLE_LIMIT(normal, smoke) (getenv("GAUL_EXAMPLE_SMOKE") ? (smoke) : (normal))
#endif
