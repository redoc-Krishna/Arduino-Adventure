/*
 * Hardware Test Sketch (ESP8266 + MH-FMD 3-Pin Buzzer + LED)
 * No TFT or copper track needed — tests ESP8266, 330/220 Ohm LED, and MH-FMD buzzer.
 *
 * Connections:
 *   LED (+): NodeMCU D1 (GPIO5) -> 330 Ohm (or 220 Ohm) -> LED (+) -> LED (-) -> GND
 *   MH-FMD Buzzer: VCC -> 3V3 | GND -> GND | I/O -> D8 (GPIO15) [Active LOW]
 *   Power: USB cable to PC (Open Serial Monitor at 115200 baud)
 */

const uint8_t TEST_LED = 5;  // D1 (GPIO5)
const uint8_t BUZZER   = 15; // D8 (GPIO15, MH-FMD Active LOW)

void beepAndBlink(uint16_t ms) {
  digitalWrite(TEST_LED, HIGH);
  digitalWrite(BUZZER, LOW);   // MH-FMD ON
  delay(ms);
  digitalWrite(TEST_LED, LOW);
  digitalWrite(BUZZER, HIGH);  // MH-FMD OFF
}

void setup() {
  Serial.begin(115200);
  pinMode(TEST_LED, OUTPUT);
  digitalWrite(TEST_LED, LOW);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);  // Keep MH-FMD OFF

  Serial.println("\n--- ESP8266 + BUZZER + LED TEST READY ---");
  for (uint8_t i = 0; i < 3; i++) {
    beepAndBlink(100);
    delay(150);
  }
}

void loop() {
  Serial.println("Test pulse: LED ON + Buzzer BEEP");
  beepAndBlink(150);
  delay(2000);
}
