/*
 * Minimal TFT + Buzzer + Jumper-Wire Touch Test (NodeMCU ESP8266)
 * Avoids D0 (GPIO16) and D8 (GPIO15) completely for 100% boot/flash safety!
 *
 * 1.8" ST7735 TFT (Hardware SPI, 3.3V):
 *   VCC -> 3V3 | LED -> 330R/220R -> 3V3 | GND -> GND
 *   CS  -> D4 (GPIO2) | RST -> RST (-1) | DC -> D2 (GPIO4)
 *   SDA -> D7 (GPIO13) | SCK -> D5 (GPIO14)
 *
 * MH-FMD 3-Pin Active Buzzer:
 *   VCC -> 3V3 | GND -> GND | I/O -> D1 (GPIO5) [Active LOW]
 *
 * Jumper-Wire Touch Simulation (touch either wire to GND jumper):
 *   TRACK wire -> RX (GPIO3)   [Touch to GND = simulate wire touch -> Blip 1 Heart + Beep]
 *                            (Moved from D6 because Hardware SPI claims D6 as MISO!)
 *   STOP wire  -> D3 (GPIO0)   [Touch to GND = STOP/WIN lap; touch again after finish to reset]
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t BUZZER = 5, TRACK_PIN = 3, STOP_PIN = 0; // D1, RX, D3
const int8_t  TFT_CS = 2, TFT_DC = 4, TFT_RST = -1;     // D4, D2, RST

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

uint8_t lives = 3;
bool running = true;
unsigned long startMs = 0, lastDispMs = 0, trackChangeMs = 0;
bool trackLatched = false, trackChanging = false;
char prevTime[7] = "      ";

const uint16_t HEART_BMP[12] = {
  0x1C1C, 0x3E3E, 0x7F7F, 0x7FFF, 0x7FFF, 0x3FFE,
  0x1FFC, 0x0FF8, 0x07F0, 0x03E0, 0x01C0, 0x0080
};

int16_t heartX(uint8_t i) { return 62 + i * 22; }

void beep(uint16_t ms) {
  digitalWrite(BUZZER, LOW); delay(ms); digitalWrite(BUZZER, HIGH);
}

void drawAllHearts(uint8_t count) {
  lives = count;
  for (uint8_t i = 0; i < 3; i++) {
    int16_t hx = heartX(i);
    tft.fillRect(hx - 1, 58, 22, 18, ST77XX_BLACK);
    if (i < lives) {
      for (uint8_t r = 0; r < 12; r++)
        for (uint8_t c = 0; c < 15; c++)
          if ((HEART_BMP[r] >> (14 - c)) & 1) tft.drawPixel(hx + c, 63 + r, ST77XX_RED);
    }
  }
}

void blipHeart(uint8_t idx) {
  int16_t hx = heartX(idx);
  for (uint8_t f = 1; f <= 5; f++) {
    tft.fillRect(hx - 1, 58, 22, 18, ST77XX_BLACK);
    for (uint8_t r = 0; r < 12; r++) {
      for (uint8_t c = 0; c < 15; c++) {
        if (!((HEART_BMP[r] >> (14 - c)) & 1)) continue;
        uint8_t thresh = c + ((r * 3) & 3);
        if (thresh > f * 3) tft.drawPixel(hx + c, 63 + r, ST77XX_RED);
        else if (thresh + 3 >= f * 3 && f < 5)
          tft.drawPixel(hx + c + f + ((r + f) & 1), 63 + r - f, ((r + c) & 1) ? 0xFD20 : 0x8410);
      }
    }
    delay(28);
  }
  tft.fillRect(hx - 1, 58, 22, 18, ST77XX_BLACK);
}

void drawTimeMs(uint32_t ms, bool force) {
  if (ms > 99990UL) ms = 99990UL;
  char buf[7];
  snprintf(buf, sizeof(buf), "%02lu.%02lus", ms / 1000UL, (ms % 1000UL) / 10UL);
  tft.setTextSize(3);
  tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
  for (uint8_t i = 0; i < 6; i++) {
    if (force || buf[i] != prevTime[i]) {
      tft.setCursor(16 + i * 18, 32);
      tft.write(buf[i]);
      prevTime[i] = buf[i];
    }
  }
}

void drawBanner(const char *msg, uint16_t bg, uint16_t fg) {
  tft.fillRect(0, 84, 160, 18, bg);
  tft.setTextSize(1); tft.setTextColor(fg, bg);
  tft.setCursor(8, 89); tft.print(msg);
}

void setup() {
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
  pinMode(BUZZER, OUTPUT); digitalWrite(BUZZER, HIGH);
  pinMode(TRACK_PIN, INPUT_PULLUP);
  pinMode(STOP_PIN, INPUT_PULLUP);

  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(27000000);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE);
  tft.setTextSize(1); tft.setCursor(18, 7); tft.print("BUZZ WIRE TEST MODE");
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setCursor(8, 66); tft.print("LIVES:");

  drawTimeMs(0, true);
  drawAllHearts(3);
  drawBanner("RX=HIT | D3=STOP/WIN", ST77XX_GREEN, ST77XX_BLACK);
  startMs = lastDispMs = millis();
  running = true;
  beep(100);
  Serial.println("\n--- TEST READY: RX->GND = Hit | D3->GND = Stop/Win ---");
}

void loop() {
  unsigned long now = millis();

  if (digitalRead(STOP_PIN) == LOW) {
    delay(40);
    if (digitalRead(STOP_PIN) == LOW) {
      while (digitalRead(STOP_PIN) == LOW) yield();
      if (running) {
        running = false;
        uint32_t finalMs = now - startMs;
        drawTimeMs(finalMs, true);
        drawBanner("STOPPED! D3->GND=AGAIN", ST77XX_CYAN, ST77XX_BLACK);
        for (int d : {90, 90, 90, 180}) { beep(d); delay(50); }
        Serial.printf("STOPPED at %.2fs! Touch D3->GND again to restart.\n", finalMs / 1000.0);
      } else {
        drawAllHearts(3);
        drawTimeMs(0, true);
        drawBanner("RX=HIT | D3=STOP/WIN", ST77XX_GREEN, ST77XX_BLACK);
        startMs = lastDispMs = millis();
        trackLatched = false; trackChanging = false;
        running = true;
        beep(80);
        Serial.println("RESTARTED: 3 Hearts restored.");
      }
    }
  }

  if (!running) { yield(); return; }

  if (lives > 0 && now - lastDispMs >= 40UL) {
    lastDispMs = now;
    drawTimeMs(now - startMs, false);
  }

  bool trackLow = (digitalRead(TRACK_PIN) == LOW);
  if (trackLow != trackLatched) {
    if (!trackChanging) { trackChanging = true; trackChangeMs = now; }
    else if (now - trackChangeMs >= 30UL) {
      trackLatched = trackLow; trackChanging = false;
      if (trackLatched && lives > 0) {
        lives--;
        digitalWrite(BUZZER, LOW);
        blipHeart(lives);
        if (lives == 0) delay(350);
        digitalWrite(BUZZER, HIGH);
        Serial.printf("TRACK TOUCH! Lives left: %u/3\n", lives);
        if (lives == 0) {
          running = false;
          drawBanner("GAME OVER! D3->GND=RST", ST77XX_RED, ST77XX_WHITE);
        }
      }
    }
  } else trackChanging = false;

  yield();
}
