/*
* Host tests for sbus_frame.h (no ESP32 needed):
*   cd test
*   g++ -std=c++11 -Wall -Wextra -I../src test_sbus_frame.cc -o test_sbus_frame
*   ./test_sbus_frame
*/

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "sbus_frame.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { \
  std::printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

/* Packs 16 x 11-bit channels the way a receiver does, as a reference */
static void Encode(const uint16_t ch[16], uint8_t flags, uint8_t footer,
                   uint8_t f[25]) {
  std::memset(f, 0, 25);
  f[0] = 0x0F;
  for (int i = 0; i < 16; i++) {
    for (int bit = 0; bit < 11; bit++) {
      if (ch[i] & (1 << bit)) {
        const int pos = i * 11 + bit;
        f[1 + pos / 8] |= uint8_t(1 << (pos % 8));
      }
    }
  }
  f[23] = flags;
  f[24] = footer;
}

/* PixelDrift's original hand-written unpack of CH1..CH8 (v1.0.1 to v1.5.0),
* to prove the loop in Decode() gives the same numbers */
static void OldDecode(const uint8_t *f, uint16_t out[8]) {
  const uint8_t *b = f + 1;
  out[0] = uint16_t((b[0]       | b[1] << 8)                & 0x07FF);
  out[1] = uint16_t((b[1] >> 3  | b[2] << 5)                & 0x07FF);
  out[2] = uint16_t((b[2] >> 6  | b[3] << 2  | b[4] << 10)  & 0x07FF);
  out[3] = uint16_t((b[4] >> 1  | b[5] << 7)                & 0x07FF);
  out[4] = uint16_t((b[5] >> 4  | b[6] << 4)                & 0x07FF);
  out[5] = uint16_t((b[6] >> 7  | b[7] << 1  | b[8] << 9)   & 0x07FF);
  out[6] = uint16_t((b[8] >> 2  | b[9] << 6)                & 0x07FF);
  out[7] = uint16_t((b[9] >> 5  | b[10] << 3)               & 0x07FF);
}

int main() {
  using gti::SbusData;
  namespace sbus = gti::sbus;
  uint8_t f[25];

  /* Round trip on random frames, all 16 channels and the flags */
  std::srand(1234);
  for (int run = 0; run < 100000; run++) {
    uint16_t ch[16];
    for (int i = 0; i < 16; i++) ch[i] = uint16_t(std::rand() & 0x07FF);
    const uint8_t flags = uint8_t(std::rand() & 0x0F);
    Encode(ch, flags, 0x00, f);
    CHECK(sbus::IsFrame(f));
    SbusData d;
    sbus::Decode(f, &d);
    for (int i = 0; i < 16; i++) CHECK(d.ch[i] == ch[i]);
    CHECK(d.ch17 == bool(flags & 1));
    CHECK(d.ch18 == bool(flags & 2));
    CHECK(d.lost_frame == bool(flags & 4));
    CHECK(d.failsafe == bool(flags & 8));
    uint16_t old[8];
    OldDecode(f, old);
    for (int i = 0; i < 8; i++) CHECK(d.ch[i] == old[i]);
    if (failures > 10) break;
  }

  /* Header and footer checks */
  const uint16_t mid[16] = {992, 992, 992, 992, 992, 992, 992, 992,
                            992, 992, 992, 992, 992, 992, 992, 992};
  Encode(mid, 0, 0x00, f);
  CHECK(sbus::IsFrame(f));
  Encode(mid, 0, 0x04, f);  /* SBUS2 footers */
  CHECK(sbus::IsFrame(f));
  Encode(mid, 0, 0x14, f);
  CHECK(sbus::IsFrame(f));
  Encode(mid, 0, 0x01, f);
  CHECK(!sbus::IsFrame(f));
  Encode(mid, 0, 0x00, f);
  f[0] = 0x0E;
  CHECK(!sbus::IsFrame(f));

  if (failures == 0) std::printf("All SBUS frame tests passed\n");
  return failures == 0 ? 0 : 1;
}
