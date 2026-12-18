/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#ifdef __linux__
#include <stdio.h>
#endif
#endif

double peak_bytes(void)
{
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS counters;
  if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters)) return -1;
  return (double)counters.PeakWorkingSetSize;
#else
  struct rusage usage;
#ifdef __linux__
  /* ru_maxrss may include the Python launcher's footprint before exec.
   * VmHWM describes the current process image. Fall back without procfs. */
  FILE *status = fopen("/proc/self/status", "r");
  if (status) {
    char line[256];
    unsigned long kb;
    while (fgets(line, sizeof line, status)) {
      if (sscanf(line, "VmHWM: %lu kB", &kb) == 1) {
        fclose(status);
        return kb * 1024.0;
      }
    }
    fclose(status);
  }
#endif
  if (getrusage(RUSAGE_SELF, &usage)) return -1;
#ifdef __APPLE__
  return (double)usage.ru_maxrss;
#else
  return usage.ru_maxrss * 1024.0;
#endif
#endif
}
