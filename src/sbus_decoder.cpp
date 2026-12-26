/*
* Gaz Tech Industries
* SBUS receiver decoder for ESP32
*
* Frame sync
* ----------
* An SBUS receiver sends a 25-byte frame every 7 or 14 ms with the line
* quiet in between. The usual way to find frames is to look for the 0x0F
* header after a 0x00 footer, but both bytes also turn up inside frames.
* If a few bytes are lost (for example while the ESP32 writes to flash,
* which stalls the UART driver), such a decoder can lock onto a 0x0F inside
* a frame and stay there, decoding the same wrong values from unused
* channels as good frames until the sticks or switches change those bytes.
*
* This decoder uses the quiet gap instead. The UART's RX timeout fires once
* the line has been idle for GAP_SYMBOLS_ byte times, and its event task
* calls OnBurst(), which takes everything that arrived since the last gap.
* Normally that's one frame. If the task was held up it may be a few, and
* the newest is used. A burst only counts if it is a whole number of frames
* and the last one has the right header and footer; anything else is
* counted in bad_frames() and dropped. The next gap starts clean, so a lost
* byte costs one frame and can never shift the alignment.
*
* Damaged bytes
* -------------
* SBUS has no checksum, only a parity bit on each byte. By default the ESP32
* UART still hands over a byte whose parity or stop bit is wrong, so noise on
* the wire would be read as a stick position. Begin() makes the UART throw
* such bytes away. That leaves the frame short, and it is dropped and counted
* like any other frame with a lost byte.
*/

#include "sbus_decoder.h"  // NOLINT
#include <hal/uart_ll.h>

namespace gti {
namespace {

/* HardwareSerial has no getter for its UART number, only a protected member */
struct UartNum : public HardwareSerial {
  static uint8_t Of(const HardwareSerial &uart) {
    return uart.*(&UartNum::_uart_nr);
  }
};

}  // namespace

void SbusRx::Begin() {
  if (latest_ == nullptr) {
    latest_ = xQueueCreate(1, sizeof(SbusData));
  }
  xQueueReset(latest_);
  uart_->begin(BAUD_, SERIAL_8E2, rxpin_, txpin_, inverted_);
  /* Drop bytes with a parity or stop bit error (see above). The error is
  * still reported to onReceiveError(). */
  uart_ll_discard_error_data(UART_LL_GET_HW(UartNum::Of(*uart_)), true);
  uart_->setRxTimeout(GAP_SYMBOLS_);
  /* Only when the line goes quiet, not every time the FIFO fills */
  uart_->onReceive([this]() { OnBurst(); }, true);
}

/* On the UART's event task, after each quiet gap */
void SbusRx::OnBurst() {
  size_t n = 0;
  while (uart_->available() > 0) {
    const int c = uart_->read();
    if (c < 0) break;
    buf_[n % sbus::FRAME_LEN] = uint8_t(c);
    n++;
  }
  if (n == 0) return;
  /* In whole frames, each one overwrites the one before, so buf_ now holds
  * the newest */
  if (n % sbus::FRAME_LEN != 0 || !sbus::IsFrame(buf_)) {
    bad_frames_ = bad_frames_ + 1;
    return;
  }
  SbusData f;
  sbus::Decode(buf_, &f);
  xQueueOverwrite(latest_, &f);
}

bool SbusRx::Read() {
  if (latest_ == nullptr) return false;
  return xQueueReceive(latest_, &data_, 0) == pdTRUE;
}

}  // namespace gti
