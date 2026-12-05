/*
 * Minimal TFT + Buzzer + Separate A / B / TRACK Jumper Test (NodeMCU ESP8266)
 *
 * 1.8" ST7735 TFT (Software SPI, 3.3V):
 *   VCC -> 3V3 | LED -> 330R/220R -> 3V3 | GND -> GND
 *   CS  -> D4 (GPIO2) | RST -> RST (-1) | DC -> D2 (GPIO4)
 *   SDA -> D7 (GPIO13) | SCK -> D5 (GPIO14)
 *
 * 3-Pin Buzzer Module:
 *   Signal/input -> D0 (GPIO16) | VCC -> module-rated supply | GND -> common GND
 *
 * Separate Test Jumper Wires (touch each to GND):
 *   A -> D1 (GPIO5)      [Touch GND to arm, lift to start]
 *   B -> D6 (GPIO12)     [Finish a lap; same-pad touch resets, lift starts reverse lap]
 *   TRACK -> RX (GPIO3)  [Touch to GND = Blip 1 Heart (Infinity War dust) + Beep]
 *   (Unplug RX while uploading code via USB!)
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t BUZZER = 16, A_PIN = 5, B_PIN = 12, TRACK_PIN = 3; // D0, D1, D6, RX
const int8_t  TFT_CS = 2, TFT_DC = 4, TFT_RST = -1;                   // D4, D2, RST

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, 13, 14, TFT_RST);

enum State { IDLE, ARMED, PLAYING, GAME_OVER, WIN };
State state = IDLE;

uint8_t lives = 3;
const unsigned long TOTAL_MS = 180000UL; // 3-minute countdown
unsigned long startMs = 0, lastDispMs = 0, trackChangeMs = 0, armMs = 0, liftMs = 0, stopMs = 0;
bool trackLatched = false, trackChanging = false, stopPending = false;
bool stopResetDone = false;
bool startAtA = true;
bool warn2m = false, warn1m = false, warn30s = false;
uint8_t warning = 0, warningStep = 0;
unsigned long warningAt = 0, buzzerOffMs = 0;
bool buzzerTimed = false;
uint8_t winStep = 0;
unsigned long winAt = 0;
const uint16_t WIN_NOTES[4] = {523, 659, 784, 1047};
bool blipActive = false;
uint8_t blipIndex = 0, blipFrame = 0, pendingBlips = 0;
unsigned long blipFrameMs = 0;
char prevTime[9] = "        ";

const uint16_t HEART_BMP[12] = {
  0x1C1C, 0x3E3E, 0x7F7F, 0x7FFF, 0x7FFF, 0x3FFE,
  0x1FFC, 0x0FF8, 0x07F0, 0x03E0, 0x01C0, 0x0080
};

int16_t heartX(uint8_t i) { return 52 + i * 26; }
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

void drawAllHearts(uint8_t count) {
  lives = count;
  blipActive = false;
  pendingBlips = 0;
  winStep = 0;
  stopBuzzer();
  for (uint8_t i = 0; i < 3; i++) {
    int16_t hx = heartX(i);
    tft.fillRect(hx - 2, 52, 26, 24, ST77XX_BLACK);
    if (i < lives) {
      for (uint8_t r = 0; r < 12; r++)
        for (uint8_t c = 0; c < 15; c++)
          if ((HEART_BMP[r] >> (14 - c)) & 1) tft.drawPixel(hx + c, 63 + r, ST77XX_RED);
    }
  }
}

// Draw one animation frame so the game loop can keep updating the timer and inputs.
void drawBlipFrame(uint8_t idx, uint8_t f) {
  int16_t hx = heartX(idx);
  const uint16_t dustCols[4] = {0xFD20, 0xFC00, 0x8410, 0x4208}; // Gold, orange, ash, dark ash
  tft.fillRect(hx - 2, 52, 26, 24, ST77XX_BLACK);
  for (uint8_t r = 0; r < 12; r++) {
    for (uint8_t c = 0; c < 15; c++) {
      if (!((HEART_BMP[r] >> (14 - c)) & 1)) continue;
      uint8_t thresh = c + ((r * 3) & 3);
      if (thresh > (f * 3) / 2) {
        tft.drawPixel(hx + c, 63 + r, ST77XX_RED);
      } else if (thresh + 6 >= (f * 3) / 2 && f < 14) {
        int16_t dx = hx + c + (f / 2) + ((r + f) & 1);
        int16_t dy = 63 + r - (f / 2) - ((c * 3) & 1);
        if (dx >= 0 && dx < 160 && dy >= 52 && dy < 76) {
          tft.drawPixel(dx, dy, dustCols[(r + c + f) & 3]);
        }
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
    if (now - blipFrameMs < 65UL) return;
    blipFrameMs = now;
    if (++blipFrame <= 14) {
      drawBlipFrame(blipIndex, blipFrame);
      return;
    }
    int16_t hx = heartX(blipIndex);
    tft.fillRect(hx - 2, 52, 26, 24, ST77XX_BLACK);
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

void drawTimeMs(uint32_t remMs, bool force) {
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

void drawBanner(const char *msg, uint16_t bg, uint16_t fg) {
  tft.fillRect(0, 84, 160, 18, bg);
  tft.setTextSize(1); tft.setTextColor(fg, bg);
  tft.setCursor(8, 89); tft.print(msg);
}

void updateWarnings(uint32_t remaining, unsigned long now) {
  if (!warning) {
    if (!warn2m && remaining <= 120000UL) {
      warn2m = true; warning = 1;
      drawBanner("WARNING: 2 MIN LEFT!", ST77XX_YELLOW, ST77XX_BLACK);
    } else if (!warn1m && remaining <= 60000UL) {
      warn1m = true; warning = 2;
      drawBanner("WARNING: 1 MIN LEFT!", ST77XX_ORANGE, ST77XX_BLACK);
    } else if (!warn30s && remaining <= 30000UL) {
      warn30s = true; warning = 3;
      drawBanner("WARNING: 30s LEFT!", ST77XX_RED, ST77XX_WHITE);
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

void setup() {
  pinMode(BUZZER, OUTPUT); stopBuzzer();
  pinMode(A_PIN, INPUT_PULLUP);
  pinMode(B_PIN, INPUT_PULLUP);
  pinMode(TRACK_PIN, INPUT_PULLUP);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE);
  tft.setTextSize(1); tft.setCursor(18, 7); tft.print("BUZZ WIRE TEST MODE");
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setCursor(8, 66); tft.print("LIVES:");

  drawTimeMs(TOTAL_MS, true);
  drawAllHearts(3);
  drawBanner("A(D1)->GND TO START", ST77XX_BLUE, ST77XX_WHITE);
  beep(1500, 120);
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
          if (!stopPending) { stopPending = true; stopMs = now; }
          else if (now - stopMs >= 30UL) {
            stopPending = false;
            stopResetDone = true;
            drawAllHearts(3);
            drawTimeMs(TOTAL_MS, true);
            drawBanner(startAtA ? "A RESET - LIFT TO GO" : "B RESET - LIFT TO GO", ST77XX_BLUE, ST77XX_WHITE);
            state = ARMED;
            liftMs = 0;
            beep(880, 80);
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
        drawBanner(startAtA ? "A READY - LIFT TO GO" : "B READY - LIFT TO GO", ST77XX_YELLOW, ST77XX_BLACK);
        liftMs = 0; state = ARMED;
        beep(1000, 80);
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
        trackLatched = false; trackChanging = false; stopPending = false;
        stopResetDone = false;
        warn2m = warn1m = warn30s = false; warning = warningStep = 0;
        drawBanner("RX=HIT | A/B ALTERNATE", ST77XX_ORANGE, ST77XX_BLACK);
        state = PLAYING;
        beep(1500, 120);
      }
    } else liftMs = 0;
    yield(); return;
  }

  // PLAYING state (3-minute countdown)
  unsigned long elapsed = now - startMs;
  if (elapsed >= TOTAL_MS) {
    state = GAME_OVER;
    startAtA = !startAtA;
    stopPending = false;
    stopResetDone = true;
    drawTimeMs(0, true);
    drawBanner(startAtA ? "TIME UP! RESET AT A" : "TIME UP! RESET AT B", ST77XX_RED, ST77XX_WHITE);
    beep(300, 600);
    yield(); return;
  }

  unsigned long remMs = TOTAL_MS - elapsed;
  if (now - lastDispMs >= 40UL) {
    lastDispMs = now;
    drawTimeMs(remMs, false);
  }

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
        if (lives == 0) {
          state = GAME_OVER;
          startAtA = !startAtA;
          stopPending = false;
          stopResetDone = true;
          drawBanner(startAtA ? "GAME OVER - RESET AT A" : "GAME OVER - RESET AT B", ST77XX_RED, ST77XX_WHITE);
          return;
        }
      }
    }
  } else trackChanging = false;

  if (digitalRead(targetPin()) == LOW) {
    if (!stopPending) { stopPending = true; stopMs = now; }
    else if (now - stopMs >= 30UL) {
      stopPending = false;
      startAtA = !startAtA;
      state = WIN;
      stopResetDone = true;
      drawTimeMs(remMs, true);
      drawBanner(startAtA ? "A STOPPED - TOUCH A" : "B STOPPED - TOUCH B", ST77XX_GREEN, ST77XX_BLACK);
      winStep = 1;
      winAt = now + 140;
      beep(WIN_NOTES[0], 120);
    }
  } else stopPending = false;

  yield();
}
