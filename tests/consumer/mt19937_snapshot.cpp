/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Use separate writer and reader processes, optionally on different hosts. */
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <random>
#include <vector>
#include <gaul/mt19937.h>

#define CHECK(expr) do { \
  if (!(expr)) { \
    std::fprintf(stderr, "line %d: %s failed\n", __LINE__, #expr); \
    return false; \
  } \
} while (0)

using Bytes = std::vector<unsigned char>;
using Stream = std::unique_ptr<ga_mt19937, decltype(&ga_mt19937_destroy)>;
static const unsigned positions[] = {0, 623, 624, 625, 100000};
static const size_t length = 2512;
static const uint32_t seed = 5489;

static bool write_file(const char *path)
{
  std::ofstream file(path, std::ios::binary);
  Stream rng(ga_mt19937_create(seed), ga_mt19937_destroy);
  CHECK(file && rng && ga_mt19937_state_size() == length);
  unsigned count = 0;
  for (unsigned position : positions) {
    uint32_t word;
    while (count < position) {
      CHECK(ga_mt19937_next(rng.get(), &word));
      ++count;
    }
    Bytes buf(length + 2, 0x55);
    CHECK(ga_mt19937_export(rng.get(), buf.data() + 1, length + 1));
    CHECK(buf.front() == 0x55 && buf.back() == 0x55);
    file.write(reinterpret_cast<const char *>(buf.data() + 1), length);
  }
  file.close();
  return file.good();
}

static bool read_file(const char *path)
{
  std::ifstream file(path, std::ios::binary);
  CHECK(file && ga_mt19937_state_size() == length);
  for (unsigned position : positions) {
    Stream rng(ga_mt19937_create(0), ga_mt19937_destroy);
    Bytes buf(length + 1), copy(length);
    unsigned char *data = buf.data() + 1;
    CHECK(file.read(reinterpret_cast<char *>(data), length));
    CHECK(ga_mt19937_import(rng.get(), data, length));
    CHECK(ga_mt19937_export(rng.get(), copy.data(), length));
    CHECK(std::equal(copy.begin(), copy.end(), data));
    std::mt19937 reference(seed);
    reference.discard(position);
    for (int i = 0; i < 1000; ++i) {
      uint32_t word;
      CHECK(ga_mt19937_next(rng.get(), &word));
      CHECK(word == reference());
    }
  }
  CHECK(file.peek() == std::char_traits<char>::eof());
  return true;
}

/* Re-sign malformed fields so validation cannot pass by checking CRC alone. */
static void update_crc(Bytes &buf)
{
  uint32_t crc = UINT32_MAX;
  for (size_t i = 0; i < length - 4; ++i) {
    uint32_t byte = (crc ^ buf[i]) & 255u;
    for (int bit = 0; bit < 8; ++bit)
      byte = (byte >> 1) ^ ((byte & 1) ? 0xedb88320u : 0u);
    crc = (crc >> 8) ^ byte;
  }
  for (int i = 0; i < 4; ++i)
    buf[length - 4 + i] = static_cast<unsigned char>((~crc) >> (8 * i));
}

static bool invalid_inputs()
{
  Stream rng(ga_mt19937_create(seed), ga_mt19937_destroy);
  Bytes valid(length), output(length, 0x55);
  CHECK(rng && ga_mt19937_state_size() == length);
  CHECK(!ga_mt19937_export(nullptr, output.data(), length));
  CHECK(!ga_mt19937_export(rng.get(), nullptr, length));
  CHECK(!ga_mt19937_export(rng.get(), output.data(), length - 1));
  CHECK(output == Bytes(length, 0x55));
  CHECK(ga_mt19937_export(rng.get(), valid.data(), length));
  const unsigned char prefix[] = {'G','A','U','R',1,0,1,0,112,2,0,0,113,21,0,0};
  CHECK(std::equal(prefix, prefix + sizeof prefix, valid.begin()));
  Bytes bad = valid;
  update_crc(bad);
  CHECK(bad == valid);
  CHECK(!ga_mt19937_import(nullptr, valid.data(), length));
  CHECK(!ga_mt19937_import(rng.get(), nullptr, length));
  CHECK(!ga_mt19937_import(rng.get(), valid.data(), length - 1));
  bad.push_back(0);
  CHECK(!ga_mt19937_import(rng.get(), bad.data(), bad.size()));
  bad = valid;
  bad[100] ^= 1;
  CHECK(!ga_mt19937_import(rng.get(), bad.data(), length));
  for (int offset : {0, 4, 6, 8, 12}) {
    bad = valid;
    if (offset == 12) std::fill(bad.begin() + 12, bad.end() - 4, 0);
    else ++bad[offset];  // Index 624 becomes 625.
    update_crc(bad);
    CHECK(!ga_mt19937_import(rng.get(), bad.data(), length));
    CHECK(ga_mt19937_export(rng.get(), output.data(), length));
    CHECK(output == valid);
  }
  return true;
}

int main(int argc, char **argv)
{
  if (argc == 1) return invalid_inputs() ? 0 : 1;
  if (argc == 3 && !std::strcmp(argv[1], "write")) return write_file(argv[2]) ? 0 : 1;
  if (argc == 3 && !std::strcmp(argv[1], "read")) return read_file(argv[2]) ? 0 : 1;
  return 2;
}
