/*
* Minimal stand-in for the parts of the ESP32 Arduino core the decoder uses,
* so sbus_decoder.cpp can be built and tested on a PC. Not used in Arduino
* builds.
*
* The fake UART works on what is on the wire: a test sends each byte with
* the line bits noise has flipped, and the UART checks parity and the stop
* bit like the real one. Whether a damaged byte still reaches the reader
* depends on the ERR_WR_MASK bit, which is 0 after reset, as on the chip.
*/

#ifndef GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_ARDUINO_H_
#define GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_ARDUINO_H_

#include <stdint.h>
#include <stddef.h>
#include <deque>
#include <functional>
#include "hal/uart_ll.h"

#define SERIAL_8E2 0x800003e

class HardwareSerial {
 public:
  explicit HardwareSerial(uint8_t uart_nr) : _uart_nr(uart_nr) {}
  void begin(unsigned long baud, uint32_t config, int8_t, int8_t, bool invert) {
    baud_ = baud;
    config_ = config;
    invert_ = invert;
  }
  bool setRxTimeout(uint8_t symbols) {rx_timeout_ = symbols; return true;}
  void onReceive(std::function<void(void)> cb, bool only_on_timeout = false) {
    cb_ = cb;
    only_on_timeout_ = only_on_timeout;
  }
  int available() {return static_cast<int>(rx_.size());}
  int read() {
    if (rx_.empty()) return -1;
    const uint8_t b = rx_.front();
    rx_.pop_front();
    return b;
  }

  /* Test helpers */
  /* One byte on the line. Bits 0..7 of flip are data bits noise has turned
  * over, bit 8 is the parity bit and bit 9 the stop bit. */
  void Line(uint8_t b, uint16_t flip = 0) {
    bool parity_ok = true;
    for (int i = 0; i < 9; i++) if (flip & (1 << i)) parity_ok = !parity_ok;
    const bool stop_ok = !(flip & 0x200);
    if ((!parity_ok || !stop_ok) && FakeUart(_uart_nr)->err_wr_mask) return;
    rx_.push_back(uint8_t(b ^ (flip & 0xFF)));
  }
  /* The line has gone quiet and the event task gets to run */
  void Gap() {if (cb_ && !rx_.empty()) cb_();}
  unsigned long baud_ = 0;
  uint32_t config_ = 0;
  bool invert_ = false;
  uint8_t rx_timeout_ = 0;
  bool only_on_timeout_ = false;

 protected:
  uint8_t _uart_nr;

 private:
  std::deque<uint8_t> rx_;
  std::function<void(void)> cb_;
};

#endif  // GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_ARDUINO_H_
