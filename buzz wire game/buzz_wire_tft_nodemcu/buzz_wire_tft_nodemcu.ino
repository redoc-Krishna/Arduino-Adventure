/*
 * Timed Buzz Wire Game (1.8" ST7735 TFT + Blip Hearts + Lift-to-Start) — NodeMCU ESP8266
 * TFT Build (Zero PCB / Perfboard or breadboard)
 * -----------------------------------------------------------------------------------------
 * Inputs (Wand connected to Common GND Bus, INPUT_PULLUP):
 *   A Pad      -> D1 (GPIO5)   [Touch to arm; lift to start]
 *   Wire Track -> D2 (GPIO4)
 *   B Pad      -> D6 (GPIO12)  [A/B alternate each lap]
 *
 * 1.8" ST7735 SPI TFT Display (3.3V Logic, Hardware SPI, no external LEDs needed):
 *   VCC -> 3V3 | LED -> 220 Ohm -> 3V3 | GND -> Common GND Bus
 *   CS  -> D4 (GPIO2) | RST -> 3V3 (-1; software reset) | DC -> D0 (GPIO16)
 *   SDA -> D7 (GPIO13) [SPI MOSI] | SCK -> D5 (GPIO14) [SPI SCK]
 *   (No external RX/GPIO3 lead is needed for USB flashing.)
 *
 * Output: 3-pin buzzer module SIG/input -> D8 (GPIO15)
 * Libraries: Adafruit GFX Library + Adafruit ST7735 and ST7789 Library
 */

#include <SPI.h>
#include <EEPROM.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t A_PIN = 5, B_PIN = 12, TRACK_PIN = 4, BUZZER = 15;
const int8_t  TFT_CS = 2, TFT_DC = 16, TFT_RST = -1; // CS->D4, DC->D0; TFT RST held at 3V3

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

enum State { IDLE, ARMED, PLAYING, GAME_OVER, WIN };
State state = IDLE;

uint8_t lives = 3;
const uint32_t TOTAL_MS = 180000UL;
unsigned long startMs = 0, lastDispMs = 0, armMs = 0, liftMs = 0;
bool trackLatched = false, trackChanging = false, stopPending = false;
bool stopResetDone = false;
bool startAtA = true;
bool warn2m = false, warn1m = false, warn30s = false;
bool buzzerTimed = false;
unsigned long trackChangeMs = 0, stopPressMs = 0;
unsigned long warningAt = 0, buzzerOffMs = 0;
uint8_t warning = 0, warningStep = 0;
bool blipActive = false;
uint8_t blipIndex = 0, blipFrame = 0, pendingBlips = 0;
unsigned long blipFrameMs = 0;
uint8_t winStep = 0;
unsigned long winAt = 0;
const uint16_t WIN_NOTES[4] = {523, 659, 784, 1047};
uint32_t bestTimes[3] = {999999, 999999, 999999};
char prevTime[9] = "        ";

// 15x12 Pixel-Art Heart (MSB = left)
const uint16_t HEART_BMP[12] = {
  0x1C1C, 0x3E3E, 0x7F7F, 0x7FFF, 0x7FFF, 0x3FFE,
  0x1FFC, 0x0FF8, 0x07F0, 0x03E0, 0x01C0, 0x0080
};

int16_t heartX(uint8_t i) { return 82 + i * 25; }
const int16_t HEART_Y = 63;
uint8_t startPin() { return startAtA ? A_PIN : B_PIN; }
uint8_t targetPin() { return startAtA ? B_PIN : A_PIN; }

void stopBuzzer() {
  noTone(BUZZER);
  digitalWrite(BUZZER, HIGH); // The original low-trigger buzzer is off at HIGH.
  buzzerTimed = false;
}

void beep(uint16_t frequency, uint16_t ms) {
  tone(BUZZER, frequency, ms);
  buzzerOffMs = millis() + ms;
  buzzerTimed = true;
}

void updateBuzzer(unsigned long now) {
  if (buzzerTimed && (int32_t)(now - buzzerOffMs) >= 0) stopBuzzer();
}

void updateWinTune(unsigned long now) {
  if (!winStep || (int32_t)(now - winAt) < 0) return;
  if (winStep == 4) winStep = 0;
  else {
    beep(WIN_NOTES[winStep++], 120);
    winAt = now + 140;
  }
}

void drawHeart(uint8_t idx) {
  int16_t hx = heartX(idx);
  tft.fillRect(hx - 1, HEART_Y - 5, 22, 18, ST77XX_BLACK);
  for (uint8_t r = 0; r < 12; r++) {
    for (uint8_t c = 0; c < 15; c++) {
      if ((HEART_BMP[r] >> (14 - c)) & 1) tft.drawPixel(hx + c, HEART_Y + r, ST77XX_RED);
    }
  }
}

void drawAllHearts(uint8_t count) {
  lives = count;
  blipActive = false;
  pendingBlips = 0;
  winStep = 0;
  stopBuzzer();
  for (uint8_t i = 0; i < 3; i++) {
    if (i < lives) drawHeart(i);
    else tft.fillRect(heartX(i) - 1, HEART_Y - 5, 22, 18, ST77XX_BLACK);
  }
}

void drawBlipFrame(uint8_t idx, uint8_t f) {
  int16_t hx = heartX(idx);
  tft.fillRect(hx - 1, HEART_Y - 5, 22, 18, ST77XX_BLACK);
  for (uint8_t r = 0; r < 12; r++) {
    for (uint8_t c = 0; c < 15; c++) {
      if (!((HEART_BMP[r] >> (14 - c)) & 1)) continue;
      uint8_t thresh = c + ((r * 3) & 3);
      if (thresh > f * 3) {
        tft.drawPixel(hx + c, HEART_Y + r, ST77XX_RED);
      } else if (thresh + 3 >= f * 3 && f < 5) {
        uint16_t dustCol = ((r + c) & 1) ? 0xFD20 : 0x8410; // Amber/ash dust specks
        tft.drawPixel(hx + c + f + ((r + f) & 1), HEART_Y + r - f, dustCol);
      }
    }
  }
}

void startBlipFrame(uint8_t idx, unsigned long now) {
  blipIndex = idx;
  blipFrame = 1;
  blipFrameMs = now;
  blipActive = true;
  drawBlipFrame(blipIndex, blipFrame);
}

void blipHeart(uint8_t idx, unsigned long now) {
  if (blipActive) pendingBlips |= 1U << idx;
  else startBlipFrame(idx, now);
}

void updateBlipHeart(unsigned long now) {
  if (blipActive) {
    if (now - blipFrameMs < 28UL) return;
    blipFrameMs = now;
    if (++blipFrame <= 5) {
      drawBlipFrame(blipIndex, blipFrame);
      return;
    }
    int16_t hx = heartX(blipIndex);
    tft.fillRect(hx - 1, HEART_Y - 5, 22, 18, ST77XX_BLACK);
    blipActive = false;
  }
  for (uint8_t i = 3; i > 0; i--) {
    uint8_t idx = i - 1;
    uint8_t mask = 1U << idx;
    if (pendingBlips & mask) {
      pendingBlips &= ~mask;
      startBlipFrame(idx, now);
      return;
    }
  }
}

void drawTimeMs(uint32_t remMs, bool force = false) {
  uint32_t totalSec = remMs / 1000UL;
  uint32_t cs = (remMs % 1000UL) / 10UL;
  char buf[9];
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u", (unsigned)(totalSec / 60), (unsigned)(totalSec % 60), (unsigned)cs);
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
  for (uint8_t i = 0; i < 8; i++) {
    if (force || buf[i] != prevTime[i]) {
      tft.setCursor(28 + i * 12, 34);
      tft.write(buf[i]);
      prevTime[i] = buf[i];
    }
  }
}

void drawStatusBanner(const char *msg, uint16_t bg, uint16_t fg) {
  tft.fillRect(0, 82, 160, 18, bg);
  tft.setTextSize(1);
  tft.setTextColor(fg, bg);
  tft.setCursor(8, 87);
  tft.print(msg);
}

void updateWarnings(uint32_t remaining, unsigned long now) {
  if (!warning) {
    if (!warn2m && remaining <= 120000UL) {
      warn2m = true; warning = 1;
      drawStatusBanner("WARNING: 2 MIN LEFT!", ST77XX_YELLOW, ST77XX_BLACK);
    } else if (!warn1m && remaining <= 60000UL) {
      warn1m = true; warning = 2;
      drawStatusBanner("WARNING: 1 MIN LEFT!", ST77XX_ORANGE, ST77XX_BLACK);
    } else if (!warn30s && remaining <= 30000UL) {
      warn30s = true; warning = 3;
      drawStatusBanner("WARNING: 30s LEFT!", ST77XX_RED, ST77XX_WHITE);
    }
    warningStep = 0;
    warningAt = now;
  }
  if (!warning || (int32_t)(now - warningAt) < 0) return;

  uint16_t frequency = warning == 1 ? 880 : warning == 2 ? 660 : 440;
  uint16_t duration = warning == 1 ? 60 : warning == 2 ? 120 : 70;
  uint16_t gap = warning == 1 ? 60 : warning == 2 ? 80 : 50;
  beep(frequency, duration);
  if (++warningStep == (warning == 3 ? 3 : 2)) warning = warningStep = 0;
  else warningAt = now + duration + gap;
}

void drawLeaderboard() {
  tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
  tft.setCursor(6, 104); tft.print("BEST:");
  for (uint8_t i = 0; i < 3; i++) {
    tft.setCursor(42 + i * 40, 104);
    if (bestTimes[i] >= 999999) tft.print("--");
    else tft.printf("%lu.%02lu", (unsigned long)(bestTimes[i] / 1000UL), (unsigned long)(bestTimes[i] % 1000UL / 10UL));
  }
  tft.setTextColor(0x7BEF, ST77XX_BLACK);
  tft.setCursor(6, 117); tft.print("Touch A/B & lift!");
}

void saveScore(uint32_t ms) {
  for (uint8_t i = 0; i < 3; i++) {
    if (ms < bestTimes[i]) {
      for (int j = 2; j > i; j--) bestTimes[j] = bestTimes[j - 1];
      bestTimes[i] = ms;
      EEPROM.write(0, 0xB2); EEPROM.put(4, bestTimes); EEPROM.commit();
      Serial.printf("NEW HIGH SCORE #%d: %lu.%02lus!\n", i + 1, (unsigned long)(ms / 1000UL), (unsigned long)(ms % 1000UL / 10UL));
      break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(A_PIN, INPUT_PULLUP); pinMode(B_PIN, INPUT_PULLUP); pinMode(TRACK_PIN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT); stopBuzzer();

  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(27000000);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE);
  tft.setTextSize(1); tft.setCursor(16, 7); tft.print("BUZZ WIRE GAME (TFT)");
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setCursor(10, 66); tft.print("LIVES:");

  EEPROM.begin(32);
  if (EEPROM.read(0) == 0xB2) EEPROM.get(4, bestTimes);

  drawTimeMs(TOTAL_MS, true);
  drawAllHearts(3);
  drawStatusBanner("TOUCH A TO START", ST77XX_BLUE, ST77XX_WHITE);
  drawLeaderboard();
  Serial.println("\n--- BUZZ WIRE (1.8\" TFT) READY --- Touch A & lift off!");
}

void loop() {
  unsigned long now = millis();
  updateBuzzer(now);
  updateWinTune(now);
  updateBlipHeart(now);

  if (state == IDLE || state == GAME_OVER || state == WIN) {
    if (state != IDLE) {
      if (state == GAME_OVER && (blipActive || pendingBlips)) { yield(); return; }
      if (digitalRead(startPin()) == LOW) {
        if (!stopResetDone) {
          if (!stopPending) { stopPending = true; stopPressMs = now; }
          else if (now - stopPressMs >= 30UL) {
            stopPending = false;
            stopResetDone = true;
            drawAllHearts(3);
            drawTimeMs(TOTAL_MS, true);
            drawStatusBanner(startAtA ? "A RESET - LIFT TO GO" : "B RESET - LIFT TO GO", ST77XX_BLUE, ST77XX_WHITE);
            state = ARMED;
            liftMs = 0;
            beep(880, 80);
            Serial.printf("Timer reset to 3:00 at %c. Lift to start the reverse lap.\n", startAtA ? 'A' : 'B');
          }
        }
        yield(); return;
      }
      stopPending = stopResetDone = false;
      yield(); return;
    }

    if (digitalRead(startPin()) == LOW) {
      if (!armMs) armMs = now ? now : 1;
      else if (now - armMs >= 30UL) {
        armMs = 0;
        drawAllHearts(3);
        drawTimeMs(TOTAL_MS, true);
        drawStatusBanner(startAtA ? "A READY - LIFT TO GO" : "B READY - LIFT TO GO", ST77XX_YELLOW, ST77XX_BLACK);
        tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
        liftMs = 0; state = ARMED;
        beep(1000, 80);
        Serial.printf("Endpoint %c ready. Lift to start the lap.\n", startAtA ? 'A' : 'B');
      }
    } else armMs = 0;
    yield(); return;
  }

  if (state == ARMED) {
    if (digitalRead(startPin()) == HIGH) {
      if (!liftMs) liftMs = now ? now : 1;
      else if (now - liftMs >= 20UL) {
        liftMs = 0;
        startMs = lastDispMs = millis();
        trackLatched = false; trackChanging = false; stopPending = false; stopResetDone = false;
        warn2m = warn1m = warn30s = false; warning = warningStep = 0;
        drawStatusBanner("GO! AVOID THE WIRE!", ST77XX_ORANGE, ST77XX_BLACK);
        state = PLAYING;
        beep(1500, 120);
        Serial.printf("GO! Travel from %c to %c.\n", startAtA ? 'A' : 'B', startAtA ? 'B' : 'A');
      }
    } else liftMs = 0;
    yield(); return;
  }

  // PLAYING state
  unsigned long elapsed = now - startMs;
  if (elapsed >= TOTAL_MS) {
    state = GAME_OVER;
    startAtA = !startAtA;
    stopPending = false;
    stopResetDone = true;
    drawTimeMs(0, true);
    drawStatusBanner(startAtA ? "TIME UP! RESET AT A" : "TIME UP! RESET AT B", ST77XX_RED, ST77XX_WHITE);
    drawLeaderboard();
    beep(300, 600);
    yield(); return;
  }

  uint32_t remMs = TOTAL_MS - elapsed;
  if (now - lastDispMs >= 40UL) { lastDispMs = now; drawTimeMs(remMs); }
  updateWarnings(remMs, now);

  bool trackLow = (digitalRead(TRACK_PIN) == LOW);
  if (trackLow != trackLatched) {
    if (!trackChanging) { trackChanging = true; trackChangeMs = now; }
    else if (now - trackChangeMs >= 30UL) {
      trackLatched = trackLow; trackChanging = false;
      if (trackLatched && lives > 0) {
        lives--;
        blipHeart(lives, now);
        if (lives == 0) beep(300, 600);
        else beep(500, 180);
        Serial.printf("BLIP! Hearts left: %u/3\n", (unsigned)lives);
        if (lives == 0) {
          state = GAME_OVER;
          startAtA = !startAtA;
          stopPending = false;
          stopResetDone = true;
          drawStatusBanner(startAtA ? "GAME OVER - RESET AT A" : "GAME OVER - RESET AT B", ST77XX_RED, ST77XX_WHITE);
          drawLeaderboard();
          Serial.printf("GAME OVER! Touch %c again to reset, then lift to retry.\n", startAtA ? 'A' : 'B');
          return;
        }
      }
    }
  } else trackChanging = false;

  if (digitalRead(targetPin()) == LOW) {
    if (!stopPending) { stopPending = true; stopPressMs = now; }
    else if (now - stopPressMs >= 30UL) {
      stopPending = false;
      uint32_t finalMs = now - startMs;
      startAtA = !startAtA;
      state = WIN;
      stopResetDone = true;
      drawTimeMs(finalMs, true);
      saveScore(finalMs);
      drawStatusBanner(startAtA ? "A STOPPED - TOUCH A" : "B STOPPED - TOUCH B", ST77XX_GREEN, ST77XX_BLACK);
      drawLeaderboard();
      Serial.printf("FINISHED in %lu.%02lus!\n", (unsigned long)(finalMs / 1000UL), (unsigned long)(finalMs % 1000UL / 10UL));
      winStep = 1;
      winAt = now + 140;
      beep(WIN_NOTES[0], 120);
      Serial.printf("Lap stopped at %c. Lift and touch it again to reset.\n", startAtA ? 'A' : 'B');
    }
  } else stopPending = false;

  yield();
}
