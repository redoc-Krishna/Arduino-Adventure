/*
 * Timed Buzz Wire Game (1.8" ST7735 TFT + Top-3 High Scores) — NodeMCU ESP8266
 * Zero PCB / Perfboard Edition (does not modify buzz_wire_nodemcu.ino)
 * ----------------------------------------------------------------------------
 * Inputs (Wand connected to Common GND Bus, INPUT_PULLUP):
 *   Start Pad  -> D1 (GPIO5)
 *   Wire Track -> D2 (GPIO4)
 *   Stop Pad   -> D6 (GPIO12)  [Moved from D5 so Hardware SPI SCK can use D5]
 *
 * 1.8" ST7735 SPI TFT Display (3.3V Logic, Hardware SPI):
 *   VCC -> 3V3
 *   LED -> 100 Ohm -> 3V3
 *   GND -> Common GND Bus
 *   CS  -> Common GND Bus (TFT_CS = -1; always selected)
 *   RST -> NodeMCU RST   (TFT_RST = -1)
 *   DC  -> D0 (GPIO16)
 *   SDA -> D7 (GPIO13)   [Hardware SPI MOSI]
 *   SCK -> D5 (GPIO14)   [Hardware SPI SCK]
 *
 * Outputs:
 *   Passive Buzzer -> D8 (GPIO15) (+) / Common GND Bus (-)
 *   3 Strike LEDs  -> Active LOW (3V3 -> 220 Ohm -> LED(+) -> LED(-) -> GPIO):
 *                     LED1: D3 (GPIO0), LED2: D4 (GPIO2), LED3: RX (GPIO3)
 *
 * Required Libraries (Arduino Library Manager):
 *   - Adafruit GFX Library
 *   - Adafruit ST7735 and ST7789 Library
 */

#include <SPI.h>
#include <EEPROM.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t START_PIN = 5, TRACK_PIN = 4, STOP_PIN = 12; // D1, D2, D6
const int8_t  TFT_CS = -1, TFT_RST = -1, TFT_DC = 16;      // CS->GND, RST->RST, DC->D0
const uint8_t BUZZER = 15;                                 // D8
const uint8_t STRIKE_LEDS[3] = {0, 2, 3};                  // D3, D4, RX (Active LOW)

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

enum State { IDLE, PLAYING, GAME_OVER, WIN };
State state = IDLE;

uint8_t strikes = 0;
unsigned long startMs = 0, lastDispMs = 0;
bool trackLatched = false, trackChanging = false;
unsigned long trackChangeMs = 0;
bool stopPending = false;
unsigned long stopPressMs = 0;
uint32_t bestTimes[3] = {999999, 999999, 999999};

void drawHeader() {
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE);
  tft.setTextSize(1);
  tft.setCursor(16, 7);
  tft.print("BUZZ WIRE GAME (TFT)");
}

void drawTimeMs(uint32_t ms) {
  if (ms > 99990UL) ms = 99990UL;
  char buf[10];
  snprintf(buf, sizeof(buf), "%02lu.%02lus", ms / 1000UL, (ms % 1000UL) / 10UL);
  tft.setTextSize(3);
  tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
  tft.setCursor(16, 32);
  tft.print(buf);
}

void drawStrikesUI(uint8_t count) {
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setCursor(10, 66);
  tft.printf("STRIKES: %d/3", count);
  for (uint8_t i = 0; i < 3; i++) {
    uint16_t col = (i < count) ? ST77XX_RED : 0x2104; // dark grey when off
    tft.fillCircle(104 + i * 18, 69, 6, col);
    tft.drawCircle(104 + i * 18, 69, 6, ST77XX_WHITE);
  }
}

void drawStatusBanner(const char *msg, uint16_t bg, uint16_t fg) {
  tft.fillRect(0, 82, 160, 18, bg);
  tft.setTextSize(1);
  tft.setTextColor(fg, bg);
  tft.setCursor(8, 87);
  tft.print(msg);
}

void drawLeaderboard() {
  tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
  tft.setCursor(6, 104);
  tft.print("BEST:");
  for (uint8_t i = 0; i < 3; i++) {
    tft.setCursor(42 + i * 40, 104);
    if (bestTimes[i] >= 999999) {
      tft.print("--");
    } else {
      tft.printf("%.1f", bestTimes[i] / 1000.0);
    }
  }
  tft.setTextColor(0x7BEF, ST77XX_BLACK);
  tft.setCursor(6, 117);
  tft.print("Touch START pad to play");
}

void setStrikes(uint8_t count) {
  for (uint8_t i = 0; i < 3; i++) {
    digitalWrite(STRIKE_LEDS[i], (i < count) ? LOW : HIGH);
  }
  drawStrikesUI(count);
}

void loadScores() {
  EEPROM.begin(32);
  if (EEPROM.read(0) == 0xB2) {
    EEPROM.get(4, bestTimes);
  }
}

void saveScore(uint32_t ms) {
  for (uint8_t i = 0; i < 3; i++) {
    if (ms < bestTimes[i]) {
      for (int j = 2; j > i; j--) bestTimes[j] = bestTimes[j - 1];
      bestTimes[i] = ms;
      EEPROM.write(0, 0xB2);
      EEPROM.put(4, bestTimes);
      EEPROM.commit();
      Serial.printf("NEW HIGH SCORE #%d: %.2fs!\n", i + 1, ms / 1000.0);
      break;
    }
  }
}

void setup() {
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
  pinMode(START_PIN, INPUT_PULLUP);
  pinMode(TRACK_PIN, INPUT_PULLUP);
  pinMode(STOP_PIN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);
  for (uint8_t p : STRIKE_LEDS) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }

  tft.initR(INITR_BLACKTAB); // Use INITR_GREENTAB or INITR_REDTAB if colors/edges shift
  tft.setRotation(1);        // 160x128 landscape

  loadScores();
  drawHeader();
  drawTimeMs(0);
  setStrikes(0);
  drawStatusBanner("READY! TOUCH START", ST77XX_GREEN, ST77XX_BLACK);
  drawLeaderboard();
  Serial.println("\n--- BUZZ WIRE GAME (1.8\" TFT) READY --- Touch START pad with wand!");
}

void loop() {
  unsigned long now = millis();

  if (state == IDLE || state == GAME_OVER || state == WIN) {
    if (digitalRead(START_PIN) == LOW) {
      delay(40);
      if (digitalRead(START_PIN) == LOW) {
        strikes = 0;
        setStrikes(0);
        startMs = millis();
        lastDispMs = startMs;
        trackLatched = false;
        trackChanging = false;
        stopPending = false;
        drawTimeMs(0);
        drawStatusBanner("GO! AVOID THE WIRE!", ST77XX_ORANGE, ST77XX_BLACK);
        tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
        state = PLAYING;
        tone(BUZZER, 1500, 120);
        Serial.println("GO! Navigate to STOP pad (max 2 touches)!");
      }
    }
    yield();
    return;
  }

  // PLAYING state
  if (now - lastDispMs >= 40) {
    lastDispMs = now;
    drawTimeMs(now - startMs);
  }

  // Edge-triggered + 30ms debounced wire track touch
  bool trackLow = (digitalRead(TRACK_PIN) == LOW);
  if (trackLow != trackLatched) {
    if (!trackChanging) {
      trackChanging = true;
      trackChangeMs = now;
    } else if (now - trackChangeMs >= 30) {
      trackLatched = trackLow;
      trackChanging = false;
      if (trackLatched) {
        strikes++;
        setStrikes(strikes);
        Serial.printf("BUZZ! Strike %d/3\n", strikes);

        if (strikes >= 3) {
          state = GAME_OVER;
          drawStatusBanner("GAME OVER! 3 STRIKES", ST77XX_RED, ST77XX_WHITE);
          drawLeaderboard();
          tone(BUZZER, 300, 600);
          Serial.println("GAME OVER (3 strikes)! Touch START pad to retry.");
          return;
        } else {
          tone(BUZZER, 500, 180);
        }
      }
    }
  } else {
    trackChanging = false;
  }

  // Check STOP pad (30ms debounce)
  if (digitalRead(STOP_PIN) == LOW) {
    if (!stopPending) {
      stopPending = true;
      stopPressMs = now;
    } else if (now - stopPressMs >= 30) {
      stopPending = false;
      uint32_t finalMs = now - startMs;
      state = WIN;
      drawTimeMs(finalMs);
      saveScore(finalMs);
      drawStatusBanner("FINISHED! YOU WIN!", ST77XX_GREEN, ST77XX_BLACK);
      drawLeaderboard();
      Serial.printf("FINISHED in %.2fs!\n", finalMs / 1000.0);
      const int chime[] = {523, 659, 784, 1047};
      for (int f : chime) { tone(BUZZER, f, 120); delay(140); }
      noTone(BUZZER);
      Serial.println("Touch START pad to play again.");
    }
  } else {
    stopPending = false;
  }

  yield();
}
