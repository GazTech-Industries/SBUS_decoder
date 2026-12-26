/*
* Host tests for sbus_decoder.cpp, using the fake UART in core/ (no ESP32
* needed):
*   cd test
*   g++ -std=c++11 -Wall -Wextra -DESP32 -Icore -I../src ../src/sbus_decoder.cpp test_sbus_decoder.cc -o test_sbus_decoder
*   ./test_sbus_decoder
*/

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "sbus_decoder.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { \
  std::printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

struct Frame {
  uint8_t b[25];
};

/* A frame with every channel at v */
static Frame Make(uint16_t v) {
  Frame f;
  std::memset(f.b, 0, sizeof(f.b));
  f.b[0] = 0x0F;
  for (int bit = 0; bit < 16 * 11; bit++) {
    if (v & (1 << (bit % 11))) f.b[1 + bit / 8] |= uint8_t(1 << (bit % 8));
  }
  return f;
}

static void Send(HardwareSerial *uart, const Frame &f) {
  for (int i = 0; i < 25; i++) uart->Line(f.b[i]);
}

static bool AllAt(const gti::SbusData &d, uint16_t v) {
  for (int i = 0; i < 16; i++) if (d.ch[i] != v) return false;
  return true;
}

int main() {
  /* A clean frame */
  {
    HardwareSerial uart(1);
    gti::SbusRx rx(&uart, 16);
    CHECK(!rx.Read());  /* before Begin() */
    rx.Begin();
    CHECK(uart.baud_ == 100000);
    CHECK(uart.config_ == SERIAL_8E2);
    CHECK(uart.invert_);
    CHECK(uart.only_on_timeout_);
    CHECK(!rx.Read());
    Send(&uart, Make(992));
    uart.Gap();
    CHECK(rx.Read());
    CHECK(AllAt(rx.data(), 992));
    CHECK(!rx.Read());
    CHECK(rx.bad_frames() == 0);
  }

  /* Noise turns over any one bit of the frame: data, parity or stop bit. SBUS
  * has no checksum, so parity is the only thing that shows it. The frame must
  * be dropped and counted, never read as sticks, and the next one is read. */
  {
    int wrong = 0;
    for (int byte = 0; byte < 25; byte++) {
      for (int bit = 0; bit < 10; bit++) {
        HardwareSerial uart(1);
        gti::SbusRx rx(&uart, 16);
        rx.Begin();
        const Frame f = Make(992);
        for (int i = 0; i < 25; i++) {
          uart.Line(f.b[i], i == byte ? uint16_t(1 << bit) : uint16_t(0));
        }
        uart.Gap();
        if (rx.Read()) wrong++;
        else CHECK(rx.bad_frames() == 1);
        Send(&uart, Make(1200));
        uart.Gap();
        CHECK(rx.Read());
        CHECK(AllAt(rx.data(), 1200));
      }
    }
    std::printf("one flipped bit: %d of 250 damaged frames were used\n", wrong);
    CHECK(wrong == 0);
  }

  /* The event task was held up (a flash write): up to 5 whole frames fit in
  * the UART's 128-byte FIFO. The newest is used, however many there are. */
  for (int frames = 1; frames <= 10; frames++) {
    HardwareSerial uart(1);
    gti::SbusRx rx(&uart, 16);
    rx.Begin();
    for (int i = 1; i <= frames; i++) Send(&uart, Make(uint16_t(900 + i)));
    uart.Gap();
    const bool read = rx.Read();
    if (!read) std::printf("%d frames in one burst: all thrown away\n", frames);
    CHECK(read);
    CHECK(AllAt(rx.data(), uint16_t(900 + frames)));
    CHECK(rx.bad_frames() == 0);
  }

  /* Any number of lost bytes in a late burst: dropped, never shifted */
  for (int lost = 1; lost < 25; lost++) {
    HardwareSerial uart(1);
    gti::SbusRx rx(&uart, 16);
    rx.Begin();
    Send(&uart, Make(1000));
    Send(&uart, Make(1000));
    const Frame f = Make(1000);
    for (int i = lost; i < 25; i++) uart.Line(f.b[i]);
    Send(&uart, Make(1000));
    uart.Gap();
    CHECK(!rx.Read());
    CHECK(rx.bad_frames() == 1);
  }

  if (failures == 0) std::printf("All SBUS decoder tests passed\n");
  return failures == 0 ? 0 : 1;
}
