/*
* Gaz Tech Industries
* SBUS frame helpers
*
* Plain functions for checking and unpacking one 25-byte SBUS frame. They
* don't touch the UART, so they also build on a PC (see test/).
*
* Frame (100000 baud 8E2, inverted):
*   [0]      0x0F header
*   [1..22]  16 channels x 11 bits, least significant bit first
*   [23]     flags: bit 0 CH17, bit 1 CH18, bit 2 lost frame, bit 3 failsafe
*   [24]     footer: 0x00 (SBUS), or xxxx0100 (SBUS2)
*/

#ifndef GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_FRAME_H_
#define GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_FRAME_H_

#include <stdint.h>

namespace gti {

struct SbusData {
  static constexpr int8_t NUM_CH = 16;
  /* Raw 11-bit channel values, 0..2047. Most receivers send about 172..1811
  * (FrSky) or 192..1792 (FlySky), with about 992 at centre. */
  uint16_t ch[NUM_CH];
  /* The two digital channels in the flags byte */
  bool ch17;
  bool ch18;
  /* The receiver missed this frame from the transmitter and repeated old
  * values. Some receivers set this on live frames too; see the README. */
  bool lost_frame;
  /* The receiver has lost the transmitter and is sending its failsafe
  * positions */
  bool failsafe;
};

namespace sbus {

constexpr uint8_t FRAME_LEN = 25;
constexpr uint8_t HEADER = 0x0F;

/* A whole frame with the right first and last bytes? */
inline bool IsFrame(const uint8_t *f) {
  return f[0] == HEADER && (f[24] == 0x00 || (f[24] & 0x0F) == 0x04);
}

/* Unpacks a frame that passed IsFrame() */
inline void Decode(const uint8_t *f, SbusData *out) {
  const uint8_t *payload = f + 1;
  for (uint8_t i = 0; i < SbusData::NUM_CH; i++) {
    const uint16_t first_bit = i * 11;
    const uint8_t byte = first_bit / 8;
    const uint8_t shift = first_bit % 8;
    /* 11 bits starting at `shift` span two or three bytes; byte + 2 never
    * runs past the 22 payload bytes, because it's only needed when
    * shift > 5, which never happens on the last channel. */
    uint32_t bits = payload[byte] | (uint32_t(payload[byte + 1]) << 8);
    if (shift > 5) bits |= uint32_t(payload[byte + 2]) << 16;
    out->ch[i] = uint16_t((bits >> shift) & 0x07FF);
  }
  const uint8_t flags = f[23];
  out->ch17 = flags & 0x01;
  out->ch18 = flags & 0x02;
  out->lost_frame = flags & 0x04;
  out->failsafe = flags & 0x08;
}

}  // namespace sbus
}  // namespace gti

#endif  // GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_FRAME_H_
