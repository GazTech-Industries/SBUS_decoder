/*
* Gaz Tech Industries
* SBUS receiver decoder for ESP32
*
* Finds frames by the quiet gap the receiver leaves between them, not by
* searching the byte stream for 0x0F. See sbus_decoder.cpp and the README.
*/

#ifndef GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_DECODER_H_
#define GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_DECODER_H_

#if !defined(ESP32)
#error "Gaz Tech Industries SBUS needs an ESP32 (it uses the ESP32 UART's RX timeout)"
#endif

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "sbus_frame.h"

namespace gti {

class SbusRx {
 public:
  /* rxpin -1 uses the UART's default RX pin. SBUS is idle low (inverted);
  * the ESP32 UART inverts it in hardware, so no external inverter is
  * needed. Pass inverted = false for a receiver with an un-inverted
  * output. No TX pin is claimed unless one is given. */
  explicit SbusRx(HardwareSerial *bus, const int8_t rxpin = -1,
                  const int8_t txpin = -1, const bool inverted = true)
      : uart_(bus), rxpin_(rxpin), txpin_(txpin), inverted_(inverted) {}
  /* Starts the UART at 100000 8E2 and starts listening. It takes over the
  * UART's onReceive() callback. onReceiveError() is left free for you. */
  void Begin();
  /* Returns true if a new frame came in since the last call. Call it from
  * loop(); frames are collected in the background, so a slow loop() only
  * skips to the newest frame. */
  bool Read();
  /* The frame Read() last returned true for */
  inline SbusData data() const {return data_;}
  /* Bursts of bytes thrown away because they weren't whole frames (lost or
  * garbled bytes). A few during a flash write are normal; a count that
  * climbs all the time points at wiring, inversion or noise. */
  inline uint32_t bad_frames() const {return bad_frames_;}

 private:
  /* Line quiet for this many symbols (bytes) ends a burst: about 0.9 ms at
  * 100000 baud. Bytes within a frame are back to back, and frames are at
  * least 4 ms apart (7 or 14 ms on most receivers). */
  static constexpr uint8_t GAP_SYMBOLS_ = 8;
  static constexpr uint32_t BAUD_ = 100000;
  /* Room for a few frames, in case the UART's event task was held up */
  static constexpr size_t BUF_LEN_ = sbus::FRAME_LEN * 3;

  HardwareSerial *uart_;
  int8_t rxpin_, txpin_;
  bool inverted_;
  /* Holds the newest frame (overwritten), from the event task to Read() */
  QueueHandle_t latest_ = nullptr;
  uint8_t buf_[BUF_LEN_];
  volatile uint32_t bad_frames_ = 0;
  SbusData data_ = {};

  void OnBurst();
};

}  // namespace gti

#endif  // GAZ_TECH_INDUSTRIES_SBUS_SRC_SBUS_DECODER_H_
