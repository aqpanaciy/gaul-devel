#include <gaul.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

/* The client build copies its imported DLL beside the executable. */
static int local_gaul_dll(void)
{
  wchar_t exe[32768], dll[32768];
  HMODULE module = GetModuleHandleW(L"gaul.dll");
  DWORD n = GetModuleFileNameW(NULL, exe, 32768);
  DWORD m = module ? GetModuleFileNameW(module, dll, 32768) : 0;
  wchar_t *slash;
  if (!n || !m || n >= 32768 || m >= 32768) return 0;
  slash = wcsrchr(exe, L'\\');
  if (!slash) return 0;
  n = (DWORD)(slash - exe + 1);
  return m > n && _wcsnicmp(exe, dll, n) == 0 && _wcsicmp(dll + n, L"gaul.dll") == 0;
}
#endif

int main(void)
{
  gaulbyte data[16] = {0};
  uint32_t word, repeated;
  double unit;
  unsigned char snapshot[2512];
  ga_mt19937 *rng;
#ifdef _WIN32
  if (!local_gaul_dll()) {
    fprintf(stderr, "Expected gaul.dll beside the client executable\n");
    return 1;
  }
#endif
  random_init();
  rng = ga_mt19937_create(5489u);
  if (!rng) return 1;
  if (!ga_mt19937_next(rng, &word) || word != 3499211612u ||
      !ga_mt19937_seed(rng, 5489u) ||
      ga_mt19937_state_size() != sizeof snapshot ||
      !ga_mt19937_export(rng, snapshot, sizeof snapshot) ||
      !ga_mt19937_bounded(rng, 17, &word) || word >= 17 ||
      !ga_mt19937_uniform(rng, &unit) || !(unit >= 0.0 && unit < 1.0) ||
      !ga_mt19937_import(rng, snapshot, sizeof snapshot) ||
      !ga_mt19937_bounded(rng, 17, &repeated) || repeated != word) {
    ga_mt19937_destroy(rng);
    return 1;
  }
  ga_mt19937_destroy(rng);
  if (random_rand() != 2697212993u) return 1;
  ga_bit_encode_gray_real(data, 0, 64, 64, -0.375);
  printf("GAUL %s, pointer %zu, long %zu, size_t %zu\n",
         GA_VERSION_STRING, sizeof(void *), sizeof(long), sizeof(size_t));
  return ga_get_major_version() != GA_MAJOR_VERSION ||
         ga_get_minor_version() != GA_MINOR_VERSION ||
         ga_get_patch_version() != GA_PATCH_VERSION ||
         ga_bit_decode_gray_real(data, 0, 64, 64) != -0.375;
}
