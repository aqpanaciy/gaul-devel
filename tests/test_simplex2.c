/* New regression for the direct double implementation. The historical
 * test_simplex2.out matches the generic simplex trajectory exactly. */
#include "simplex_case.h"

int main(void)
  {
  return run_simplex(ga_simplex_double, NULL, NULL);
  }
