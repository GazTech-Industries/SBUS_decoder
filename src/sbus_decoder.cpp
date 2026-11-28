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
*/

#include "sbus_decoder.h"  // NOLINT

namespace gti {

void SbusRx::Begin() {
  if (latest_ == nullptr) {
    latest_ = xQueueCreate(1, sizeof(SbusData));
  }
  xQueueReset(latest_);
  uart_->begin(BAUD_, SERIAL_8E2, rxpin_, txpin_, inverted_);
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
    if (n < BUF_LEN_) buf_[n] = uint8_t(c);
    n++;
  }
  if (n == 0) return;
  if (n > BUF_LEN_ || n % sbus::FRAME_LEN != 0 ||
      !sbus::IsFrame(buf_ + n - sbus::FRAME_LEN)) {
    bad_frames_ = bad_frames_ + 1;
    return;
  }
  SbusData f;
  sbus::Decode(buf_ + n - sbus::FRAME_LEN, &f);
  xQueueOverwrite(latest_, &f);
}

bool SbusRx::Read() {
  if (latest_ == nullptr) return false;
  return xQueueReceive(latest_, &data_, 0) == pdTRUE;
}

}  // namespace gti
