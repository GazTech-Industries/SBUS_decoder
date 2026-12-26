# Gaz Tech Industries SBUS

SBUS receiver decoder for ESP32 (Arduino core 3.x). It reads all 16 channels, CH17/CH18 and the receiver's lost-frame and failsafe flags, and counts broken frames.

This was built from [Bolder Flight Systems SBUS](https://github.com/bolderflight/sbus). Without them, this would not be possible. 

Unlike most SBUS decoders, it finds frames by the **quiet gap** the receiver leaves between them, not by searching the byte stream for the `0x0F` header. Lost bytes (for example while the ESP32 writes to flash) cost one frame and can never leave it locked onto the wrong byte. It was written for [PixelDrift](https://github.com/Cobalt6700/pixeldrift), where the header-search approach got stuck after settings saves.

## Protocol

100000 baud, 8E2, inverted (idle low). A receiver sends a 25-byte frame every 7 ms (high speed) or 14 ms, with the line quiet in between:

| Byte | Content |
|------|---------|
| 0 | Header, always `0x0F` |
| 1-22 | 16 channels x 11 bits, least significant bit first |
| 23 | Flags: bit 0 CH17, bit 1 CH18, bit 2 lost frame, bit 3 failsafe |
| 24 | Footer: `0x00` (SBUS), or `xxxx0100` (SBUS2) |

Channel values are raw 0..2047. Most receivers send about 172..1811 (FrSky) or 192..1792 (FlySky) with about 992 at centre, so calibrate the ends for your own receiver.

## Wiring (ESP32)

```
Receiver SBUS signal ── 1k ── any free GPIO (RX)
Receiver GND ──────────────── ESP32 GND
```

No inverter is needed: the ESP32 UART inverts the signal in hardware. ESP32 pins are 3.3 V only. Most receivers' SBUS output is 3.3 V, but check yours; if it is above 3.3 V, use a divider or level shifter.

## Installing

PlatformIO (`platformio.ini`), pinned to a release tag:

```ini
lib_deps =
    https://github.com/GazTech-Industries/SBUS_decoder.git#v1.0.1
```

Arduino IDE: download the repository as a zip and use *Sketch > Include Library > Add .ZIP Library*.

## Usage

```cpp
#include "sbus_decoder.h"

gti::SbusRx sbus_rx(&Serial1, 16);  // UART, RX pin (TX is left unused)

void setup() {
  sbus_rx.Begin();
}

void loop() {
  if (sbus_rx.Read()) {
    gti::SbusData data = sbus_rx.data();
    // data.ch[0..15] are raw 0..2047, data.failsafe, data.lost_frame
  }
}
```

The full example is [examples/arduino/sbus_example](examples/arduino/sbus_example/sbus_example.ino).

| Call | Purpose |
|------|---------|
| `SbusRx(&SerialN, rx_pin, tx_pin = -1, inverted = true)` | Constructor. `rx_pin` -1 uses the UART's default pin. Pass `inverted = false` for a receiver with an un-inverted output. |
| `Begin()` | Starts the UART at 100000 8E2 and starts listening. It takes over the UART's `onReceive()` callback; `onReceiveError()` is still free for you, for example to count UART errors. |
| `Read()` | Returns true if a new frame came in since the last call. Frames are collected in the background, so a slow `loop()` just skips to the newest one. |
| `data()` | The latest frame: `ch[0..15]`, `ch17`, `ch18`, `lost_frame`, `failsafe`. |
| `bad_frames()` | Bursts thrown away because they weren't whole frames. A few during a flash write are normal; a count that climbs all the time points at wiring, inversion or noise. |

### Signal loss

- **`failsafe`**: the receiver has lost the transmitter and is sending its failsafe positions. Treat the sticks as invalid.
- **`lost_frame`**: the receiver missed this frame and repeated old values. Most receivers set it shortly before failsafe. Some set it on live frames too, so a common approach is: if two frames in a row have `lost_frame` set and the channels still moved, the receiver misuses the flag, so ignore it from then on and rely on `failsafe` only.
- **No frames at all**: some receivers stop sending when they lose the transmitter. Track the time since `Read()` last returned true, as the example does.

## How frames are found

The UART's RX timeout is set to 8 symbols (about 0.9 ms at 100000 baud). Once the line has been quiet that long, the UART's event task calls the decoder, which takes everything that arrived since the last gap. Bytes inside a frame are back to back and frames are at least 4 ms apart, so normally that is exactly one frame. If the event task was held up it may be a few, and the newest is used. A burst only counts if it is a whole number of 25-byte frames and the last one starts with `0x0F` and ends with a valid footer. Anything else is counted in `bad_frames()` and dropped, and the next gap starts clean.

SBUS has no checksum, only a parity bit on each byte. By default the ESP32 UART still hands over bytes whose parity or stop bit is wrong, so `Begin()` tells it to throw them away. The frame is then short, and it is dropped instead of being read as a stick position. The errors are still reported to `onReceiveError()`.

The newest frame is passed to `Read()` through a one-deep FreeRTOS queue, so `Read()` never blocks.

## Tests

The frame checks and channel unpacking are plain functions in [src/sbus_frame.h](src/sbus_frame.h), and the decoder itself is tested with a fake UART in `test/core`, so both can be tested on a PC:

```
cd test
g++ -std=c++11 -Wall -Wextra -I../src test_sbus_frame.cc -o test_sbus_frame
./test_sbus_frame
g++ -std=c++11 -Wall -Wextra -DESP32 -Icore -I../src ../src/sbus_decoder.cpp test_sbus_decoder.cc -o test_sbus_decoder
./test_sbus_decoder
```

GitHub Actions runs these tests and builds the example for an ESP32-S3 and an ESP32-C3 on every push.

## Licence

MIT, see [LICENSE](LICENSE).
