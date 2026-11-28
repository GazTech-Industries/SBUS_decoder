/*
* Gaz Tech Industries
* SBUS receiver decoder - example
*
* Wiring (ESP32):
*   Receiver SBUS signal -> 1k resistor -> SBUS_RX_PIN
*   Receiver ground      -> ESP32 GND
* No inverter is needed: the ESP32 UART inverts the signal in hardware.
* ESP32 pins are 3.3 V only. Most receivers' SBUS output is 3.3 V, but
* check yours; if it is above 3.3 V, use a divider or level shifter.
*/

#include "sbus_decoder.h"

/* Any free GPIO works; the ESP32 can route a UART's RX to most pins */
constexpr int8_t SBUS_RX_PIN = 16;
gti::SbusRx sbus_rx(&Serial1, SBUS_RX_PIN);
gti::SbusData data;
uint32_t last_frame_ms = 0;
uint32_t last_print_ms = 0;

void setup() {
  /* Serial to display data */
  Serial.begin(115200);
  sbus_rx.Begin();
}

void loop() {
  if (sbus_rx.Read()) {
    data = sbus_rx.data();
    last_frame_ms = millis();
  }
  /* Printing every frame would block the loop; 10 Hz is plenty to watch */
  if (millis() - last_print_ms >= 100) {
    last_print_ms = millis();
    if (millis() - last_frame_ms > 100) {
      Serial.printf("No SBUS signal (bad frames: %u)\n", sbus_rx.bad_frames());
      return;
    }
    for (int8_t i = 0; i < 8; i++) {
      Serial.print(data.ch[i]);
      Serial.print("\t");
    }
    if (data.failsafe) Serial.print("FAILSAFE ");
    if (data.lost_frame) Serial.print("lost frame ");
    Serial.print("bad frames: ");
    Serial.println(sbus_rx.bad_frames());
  }
}
