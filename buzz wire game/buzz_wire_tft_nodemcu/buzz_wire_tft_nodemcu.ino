/*
 * Timed Buzz Wire Game (1.8" ST7735 TFT + Blip Hearts + Alternating A/B Laps) — NodeMCU ESP8266
 * -----------------------------------------------------------------------------------------------
 * Course (Wand -> GND, INPUT_PULLUP): A -> D1 (GPIO5) | Track -> D2 (GPIO4) | B -> D6 (GPIO12)
 * 1.8" ST7735 SPI TFT (3.3V): VCC/LED -> 3V3 | GND -> GND | CS -> D3 (GPIO0) | RST -> RST (-1)
 *                             AO/A0 (DC) -> D0 (GPIO16) | SDA -> D7 (GPIO13) | SCK -> D5 (GPIO14)
 * MH-FMD Active-LOW Buzzer:   VCC -> 3V3 | GND -> GND | I/O -> D4 (GPIO2) [HIGH=OFF, LOW=ON]
 * Libraries: Adafruit GFX Library + Adafruit ST7735 and ST7789 Library
 */

#include <SPI.h>
#include <EEPROM.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t A_PIN = 5, B_PIN = 12, TRACK_PIN = 4, BUZZER = 2; // D1, D6, D2, D4
const int8_t  TFT_CS = 0, TFT_DC = 16, TFT_RST = -1;            // D3, D0, RST
Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

enum State { IDLE, ARMED, PLAYING, GAME_OVER, WIN };
State state = IDLE;

struct Pad { uint8_t pin; bool low, pend; unsigned long t; };
Pad padA = {A_PIN, false, false, 0}, padB = {B_PIN, false, false, 0}, padTrk = {TRACK_PIN, false, false, 0};

struct Warn { uint32_t ms; const char *txt; uint16_t bg, fg, on, gap; uint8_t cnt; };
const Warn WARNS[3] = {
  {120000UL, "WARNING: 2 MIN LEFT!", ST77XX_YELLOW, ST77XX_BLACK,  60, 60, 2},
  { 60000UL, "WARNING: 1 MIN LEFT!", ST77XX_ORANGE, ST77XX_BLACK, 120, 80, 2},
  { 30000UL, "WARNING: 30s LEFT!",   ST77XX_RED,    ST77XX_WHITE,  70, 50, 3}
};

const uint32_t TOTAL_MS = 180000UL;
uint8_t lives = 3, warnMask = 0, beepLeft = 0, blipIdx = 0, blipFrame = 0, pendingBlips = 0;
bool startAtA = true, waitRelease = false, blipActive = false, beepOn = false;
unsigned long startMs = 0, lastDispMs = 0, beepAt = 0, blipMs = 0;
uint16_t beepOnMs = 0, beepGapMs = 0;
uint32_t bestTimes[3] = {999999, 999999, 999999};
char prevTime[9] = "        ";

const uint16_t HEART_BMP[12] = {0x1C1C,0x3E3E,0x7F7F,0x7FFF,0x7FFF,0x3FFE,0x1FFC,0x0FF8,0x07F0,0x03E0,0x01C0,0x0080};
int16_t heartX(uint8_t i) { return 62 + i * 22; }
Pad &startPad()  { return startAtA ? padA : padB; }
Pad &targetPad() { return startAtA ? padB : padA; }

bool pollPad(Pad &p, unsigned long now, uint16_t ms = 30) {
  bool raw = (digitalRead(p.pin) == LOW);
  if (raw == p.low) { p.pend = false; return false; }
  if (!p.pend) { p.pend = true; p.t = now; return false; }
  if (now - p.t < ms) return false;
  p.low = raw; p.pend = false;
  return true;
}

void startBeep(uint16_t onMs, uint8_t count, uint16_t gapMs, unsigned long now) {
  beepOnMs = onMs; beepGapMs = gapMs; beepLeft = count; beepOn = true;
  digitalWrite(BUZZER, LOW); beepAt = now + onMs;
}

void updateBuzzer(unsigned long now) {
  if (!beepLeft || (int32_t)(now - beepAt) < 0) return;
  if (beepOn) {
    digitalWrite(BUZZER, HIGH); beepOn = false;
    if (--beepLeft) beepAt = now + beepGapMs;
  } else {
    digitalWrite(BUZZER, LOW); beepOn = true; beepAt = now + beepOnMs;
  }
}

void drawAllHearts(uint8_t count) {
  lives = count; blipActive = false; pendingBlips = 0;
  tft.startWrite();
  for (uint8_t i = 0; i < 3; i++) {
    int16_t hx = heartX(i);
    tft.fillRect(hx - 1, 56, 22, 20, ST77XX_BLACK);
    if (i < lives)
      for (uint8_t r = 0; r < 12; r++)
        for (uint8_t c = 0; c < 15; c++)
          if ((HEART_BMP[r] >> (14 - c)) & 1) tft.writePixel(hx + c, 63 + r, ST77XX_RED);
  }
  tft.endWrite();
}

void drawBlipFrame(uint8_t idx, uint8_t f) {
  int16_t hx = heartX(idx);
  const uint16_t dust[2] = {0xFD20, 0x8410};
  tft.startWrite();
  tft.fillRect(hx - 2, 54, 24, 22, ST77XX_BLACK);
  for (uint8_t r = 0; r < 12; r++) {
    for (uint8_t c = 0; c < 15; c++) {
      if (!((HEART_BMP[r] >> (14 - c)) & 1)) continue;
      uint8_t t = c + ((r * 3) & 3);
      if (t > f * 2) tft.writePixel(hx + c, 63 + r, ST77XX_RED);
      else if (t + 5 >= f * 2 && f < 10) {
        int16_t dx = hx + c + (f / 2) + ((r + f) & 1), dy = 63 + r - (f / 2) - ((c * 3) & 1);
        if (dx >= 0 && dx < 160 && dy >= 54 && dy < 76) tft.writePixel(dx, dy, dust[(r + c + f) & 1]);
      }
    }
  }
  tft.endWrite();
}

void updateBlipHeart(unsigned long now) {
  if (blipActive) {
    if (now - blipMs < 45UL) return;
    blipMs = now;
    if (++blipFrame < 10) { drawBlipFrame(blipIdx, blipFrame); return; }
    tft.fillRect(heartX(blipIdx) - 2, 54, 24, 22, ST77XX_BLACK);
    blipActive = false;
  }
  for (uint8_t i = 3; i > 0; i--) {
    uint8_t idx = i - 1, mask = 1U << idx;
    if (pendingBlips & mask) {
      pendingBlips &= ~mask; blipIdx = idx; blipFrame = 1; blipMs = now; blipActive = true;
      drawBlipFrame(blipIdx, blipFrame); return;
    }
  }
}

void drawTimeMs(uint32_t ms, bool force) {
  uint32_t s = ms / 1000UL, cs = (ms % 1000UL) / 10UL;
  char buf[9];
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u", (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)cs);
  tft.setTextSize(2); tft.setTextColor(ST77XX_CYAN, ST77XX_BLACK);
  for (uint8_t i = 0; i < 8; i++)
    if (force || buf[i] != prevTime[i]) { tft.setCursor(32 + i * 12, 34); tft.write(buf[i]); prevTime[i] = buf[i]; }
}

void drawBanner(const char *msg, uint16_t bg, uint16_t fg) {
  tft.fillRect(0, 82, 160, 18, bg);
  tft.setTextSize(1); tft.setTextColor(fg, bg);
  tft.setCursor(8, 87); tft.print(msg);
}

void drawLeaderboard() {
  tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
  tft.setTextSize(1); tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
  tft.setCursor(6, 104); tft.print("BEST:");
  for (uint8_t i = 0; i < 3; i++) {
    tft.setCursor(42 + i * 40, 104);
    if (bestTimes[i] >= 999999) tft.print("--");
    else tft.printf("%lu.%02lu", (unsigned long)(bestTimes[i] / 1000UL), (unsigned long)(bestTimes[i] % 1000UL / 10UL));
  }
  tft.setTextColor(0x7BEF, ST77XX_BLACK);
  tft.setCursor(6, 117); tft.print(startAtA ? "Touch A & lift!" : "Touch B & lift!");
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
  pinMode(BUZZER, OUTPUT); digitalWrite(BUZZER, HIGH);

  tft.initR(INITR_BLACKTAB); tft.setSPISpeed(27000000); tft.setRotation(1);
  // Claim D6 (GPIO12) after tft.initR() so Hardware SPI MISO doesn't override INPUT_PULLUP
  pinMode(A_PIN, INPUT_PULLUP); pinMode(B_PIN, INPUT_PULLUP); pinMode(TRACK_PIN, INPUT_PULLUP);

  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE); tft.setTextSize(1);
  tft.setCursor(16, 7); tft.print("BUZZ WIRE GAME (TFT)");
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK); tft.setCursor(8, 66); tft.print("LIVES:");

  EEPROM.begin(32);
  if (EEPROM.read(0) == 0xB2) {
    EEPROM.get(4, bestTimes);
    for (uint8_t i = 0; i < 3; i++) if (bestTimes[i] == 0 || bestTimes[i] > TOTAL_MS) bestTimes[i] = 999999;
  }

  drawTimeMs(TOTAL_MS, true);
  drawAllHearts(3);
  drawBanner("TOUCH A TO START", ST77XX_BLUE, ST77XX_WHITE);
  drawLeaderboard();
  Serial.println("\n--- BUZZ WIRE (1.8\" TFT) READY --- Touch A & lift!");
}

void loop() {
  unsigned long now = millis();
  updateBuzzer(now);
  updateBlipHeart(now);

  Pad &sp = startPad(), &tp = targetPad();
  pollPad(padA, now); pollPad(padB, now);

  if (state == IDLE || state == GAME_OVER || state == WIN) {
    if (state == GAME_OVER && (blipActive || pendingBlips)) { yield(); return; }
    if (!sp.low) waitRelease = false;
    else if (!waitRelease) {
      waitRelease = true;
      drawAllHearts(3); drawTimeMs(TOTAL_MS, true);
      drawBanner(startAtA ? "A READY - LIFT TO GO" : "B READY - LIFT TO GO", ST77XX_YELLOW, ST77XX_BLACK);
      tft.fillRect(0, 102, 160, 26, ST77XX_BLACK);
      state = ARMED;
      startBeep(80, 1, 0, now);
      Serial.printf("Endpoint %c armed. Lift to start.\n", startAtA ? 'A' : 'B');
    }
    yield(); return;
  }

  if (state == ARMED) {
    if (!sp.low) {
      startMs = lastDispMs = millis();
      padTrk.low = (digitalRead(TRACK_PIN) == LOW); padTrk.pend = false;
      waitRelease = false; warnMask = 0;
      drawBanner("GO! AVOID THE WIRE!", ST77XX_ORANGE, ST77XX_BLACK);
      state = PLAYING;
      startBeep(120, 1, 0, now);
    }
    yield(); return;
  }

  unsigned long elapsed = now - startMs;
  if (elapsed >= TOTAL_MS) {
    state = GAME_OVER; startAtA = !startAtA; waitRelease = true;
    drawTimeMs(0, true);
    drawBanner(startAtA ? "TIME UP! RESET AT A" : "TIME UP! RESET AT B", ST77XX_RED, ST77XX_WHITE);
    drawLeaderboard();
    startBeep(600, 1, 0, now);
    yield(); return;
  }

  uint32_t remMs = TOTAL_MS - elapsed;
  if (now - lastDispMs >= 40UL) { lastDispMs = now; drawTimeMs(remMs, false); }
  for (uint8_t i = 0; i < 3; i++) {
    if (!(warnMask & (1U << i)) && remMs <= WARNS[i].ms) {
      warnMask |= (1U << i);
      drawBanner(WARNS[i].txt, WARNS[i].bg, WARNS[i].fg);
      if (!beepLeft) startBeep(WARNS[i].on, WARNS[i].cnt, WARNS[i].gap, now);
    }
  }

  if (pollPad(padTrk, now) && padTrk.low && lives > 0) {
    lives--;
    if (blipActive) pendingBlips |= 1U << lives;
    else { blipIdx = lives; blipFrame = 1; blipMs = now; blipActive = true; drawBlipFrame(blipIdx, blipFrame); }
    startBeep(lives ? 180 : 600, 1, 0, now);
    if (lives == 0) {
      state = GAME_OVER; startAtA = !startAtA; waitRelease = true;
      drawBanner(startAtA ? "GAME OVER - RESET AT A" : "GAME OVER - RESET AT B", ST77XX_RED, ST77XX_WHITE);
      drawLeaderboard();
      yield(); return;
    }
  }

  if (tp.low) {
    uint32_t finalMs = now - startMs;
    startAtA = !startAtA; state = WIN; waitRelease = true;
    drawTimeMs(finalMs, true); saveScore(finalMs);
    drawBanner(startAtA ? "A STOPPED - TOUCH A" : "B STOPPED - TOUCH B", ST77XX_GREEN, ST77XX_BLACK);
    drawLeaderboard();
    startBeep(90, 4, 50, now);
  }

  yield();
}
