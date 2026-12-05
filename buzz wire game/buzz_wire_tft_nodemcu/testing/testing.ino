/*
 * Hardware Test Sketch (ESP8266 + 1.8" ST7735 TFT + MH-FMD 3-Pin Buzzer)
 * No external LED and no copper track — tests TFT display + MH-FMD buzzer.
 *
 * 1.8" ST7735 TFT Connections (Hardware SPI):
 *   VCC -> 3V3 | LED -> 330R/220R -> 3V3 | GND -> GND
 *   CS  -> D4 (GPIO2) | RST -> NodeMCU RST (-1) | DC -> D0 (GPIO16)
 *   SDA -> D7 (GPIO13) | SCK -> D5 (GPIO14)
 *
 * MH-FMD 3-Pin Buzzer:
 *   VCC -> 3V3 | GND -> GND | I/O -> D8 (GPIO15) [Active LOW]
 *
 * Libraries: Adafruit GFX Library + Adafruit ST7735 and ST7789 Library
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t BUZZER = 15;                            // D8 (GPIO15, MH-FMD Active LOW)
const int8_t  TFT_CS = 2, TFT_DC = 16, TFT_RST = -1;  // CS->D4, DC->D0, RST->RST

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
uint32_t count = 0;

void beep(uint16_t ms) {
  digitalWrite(BUZZER, LOW);   // MH-FMD ON
  delay(ms);
  digitalWrite(BUZZER, HIGH);  // MH-FMD OFF
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);  // Keep MH-FMD OFF

  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(27000000);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 24, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE);
  tft.setTextSize(1);
  tft.setCursor(22, 8);
  tft.print("TFT + BUZZER TEST");

  tft.setTextColor(ST77XX_GREEN, ST77XX_BLACK);
  tft.setCursor(12, 40);
  tft.print("TFT: OK");

  Serial.println("\n--- TFT + MH-FMD BUZZER TEST READY ---");
  beep(100);
}

void loop() {
  count++;
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
  tft.setCursor(12, 68);
  tft.printf("PULSE: %lu   ", (unsigned long)count);
  Serial.printf("Test pulse #%lu\n", (unsigned long)count);
  beep(120);
  delay(2000);
}
