/*
 * Timed Buzz Wire Game — NodeMCU ESP8266
 * -----------------------------------------------------------------------------------------------
 * Course (Wand -> GND, INPUT_PULLUP): A -> D1 (GPIO5) | Track -> D2 (GPIO4) | B -> D6 (GPIO12)
 * 1.8" ST7735 SPI TFT (3.3V): VCC -> 3V3 | LED -> 220/330R -> 3V3 | GND -> GND | CS -> D3 (GPIO0)
 *                             RST -> RST (-1) | AO/A0 (DC) -> D0 (GPIO16) | SDA -> D7 | SCK -> D5
 * MH-FMD Active-LOW Buzzer:   VCC -> 3V3 | GND -> GND | I/O -> D4 (GPIO2) [HIGH=OFF, LOW=ON]
 * Libraries: Adafruit GFX Library + Adafruit ST7735 and ST7789 Library
 */

#include <SPI.h>
#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

const uint8_t A_PIN = 5, B_PIN = 12, TRACK_PIN = 4, BUZZER = 2; // D1, D6, D2, D4
const int8_t  TFT_CS = 0, TFT_DC = 16, TFT_RST = -1;            // D3, D0, RST
Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

enum State { IDLE, ARMED, PLAYING, GAME_OVER, WIN };
State state = IDLE;

struct Pad { uint8_t pin; bool low, pend; unsigned long t; };
Pad padA = {A_PIN, false, false, 0}, padB = {B_PIN, false, false, 0}, padTrk = {TRACK_PIN, false, false, 0};

struct Warn { uint32_t ms; const char *txt; uint16_t bg, fg; };
const Warn WARNS[4] = {
  {120000UL, "WARNING: 2 MIN LEFT!", ST77XX_YELLOW, ST77XX_BLACK},
  { 90000UL, "WARNING: 1:30 LEFT!",  ST77XX_YELLOW, ST77XX_BLACK},
  { 60000UL, "WARNING: 1 MIN LEFT!", ST77XX_ORANGE, ST77XX_BLACK},
  { 30000UL, "WARNING: 30s LEFT!",   ST77XX_RED,    ST77XX_WHITE}
};

const uint32_t TOTAL_MS = 180000UL;
uint8_t lives = 5, warnMask = 0, beepLeft = 0, blipIdx = 0, blipFrame = 0, pendingBlips = 0;
bool startAtA = true, waitRelease = false, blipActive = false, beepOn = false, hitBeeping = false;
unsigned long startMs = 0, lastDispMs = 0, beepAt = 0, blipMs = 0, lastHitMs = 0;
uint16_t beepOnMs = 0, beepGapMs = 0;
uint32_t bestTimes[3] = {999999, 999999, 999999};
char prevTime[9] = "        ";

const uint16_t HEART_BMP[12] = {0x1C1C,0x3E3E,0x7F7F,0x7FFF,0x7FFF,0x3FFE,0x1FFC,0x0FF8,0x07F0,0x03E0,0x01C0,0x0080};
int16_t heartX(uint8_t i) { return 48 + i * 22; }

bool pollPad(Pad &p, unsigned long now) {
  bool raw = (digitalRead(p.pin) == LOW);
  if (raw == p.low) { p.pend = false; return false; }
  if (!p.pend) { p.pend = true; p.t = now; return false; }
  if (now - p.t < 30UL) return false;
  p.low = raw; p.pend = false;
  return true;
}

void startBeep(uint16_t onMs, uint8_t count, uint16_t gapMs, unsigned long now) {
  beepOnMs = onMs; beepGapMs = gapMs; beepLeft = count; beepOn = true;
  digitalWrite(BUZZER, LOW); beepAt = now + onMs;
}

void stopBeep() {
  digitalWrite(BUZZER, HIGH); beepOn = false; beepLeft = 0; hitBeeping = false;
}

void updateBuzzer(unsigned long now) {
  if (!beepLeft || (int32_t)(now - beepAt) < 0) return;
  if (beepOn) {
    digitalWrite(BUZZER, HIGH); beepOn = false;
    if (--beepLeft) beepAt = now + beepGapMs;
    else hitBeeping = false;
  } else {
    digitalWrite(BUZZER, LOW); beepOn = true; beepAt = now + beepOnMs;
  }
}

void drawHeart(uint8_t idx, uint8_t f) {
  int16_t hx = heartX(idx);
  const uint16_t dust[2] = {0xFD20, 0x8410};
  tft.fillRect(hx - 2, 54, 24, 22, ST77XX_BLACK);
  if (f >= 10) return;
  tft.startWrite();
  for (uint8_t r = 0; r < 12; r++) {
    for (uint8_t c = 0; c < 15; c++) {
      if (!((HEART_BMP[r] >> (14 - c)) & 1)) continue;
      uint8_t t = c + ((r * 3) & 3);
      if (f == 0 || t > f * 2) tft.writePixel(hx + c, 63 + r, ST77XX_RED);
      else if (t + 5 >= f * 2) {
        int16_t dx = hx + c + (f / 2) + ((r + f) & 1), dy = 63 + r - (f / 2) - ((c * 3) & 1);
        if (dx >= 0 && dx < 160 && dy >= 54 && dy < 76) tft.writePixel(dx, dy, dust[(r + c + f) & 1]);
      }
    }
  }
  tft.endWrite();
}

void drawAllHearts(uint8_t count) {
  lives = count; blipActive = false; pendingBlips = 0;
  for (uint8_t i = 0; i < 5; i++) drawHeart(i, i < lives ? 0 : 10);
}

void updateBlipHeart(unsigned long now) {
  if (blipActive) {
    if (now - blipMs < 45UL) return;
    blipMs = now;
    if (++blipFrame < 10) { drawHeart(blipIdx, blipFrame); return; }
    drawHeart(blipIdx, 10);
    blipActive = false;
  }
  for (uint8_t i = 5; i > 0; i--) {
    uint8_t idx = i - 1, mask = 1U << idx;
    if (pendingBlips & mask) {
      pendingBlips &= ~mask; blipIdx = idx; blipFrame = 1; blipMs = now; blipActive = true;
      drawHeart(blipIdx, blipFrame); return;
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
  tft.fillRect(0, 80, 160, 18, bg);
  tft.setTextSize(1); tft.setTextColor(fg, bg);
  tft.setCursor(8, 85); tft.print(msg);
}

void drawLeaderboard() {
  tft.fillRect(0, 100, 160, 32, ST77XX_BLACK);
  tft.setTextSize(1); tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
  tft.setCursor(8, 100); tft.print("BEST:");
  for (uint8_t i = 0; i < 3; i++) {
    tft.setCursor(46, 100 + i * 9);
    tft.printf("#%u ", (unsigned)(i + 1));
    if (bestTimes[i] >= 999999) tft.print("--");
    else tft.printf("%lu.%02lus", (unsigned long)(bestTimes[i] / 1000UL), (unsigned long)(bestTimes[i] % 1000UL / 10UL));
  }
}

struct SaveData { uint32_t sig; uint32_t best[3]; };

uint32_t buildSig() {
  uint32_t h = 2166136261UL;
  for (const char *p = __DATE__ " " __TIME__; *p; p++) h = (h ^ (uint8_t)*p) * 16777619UL;
  return h;
}

void saveScore(uint32_t ms) {
  for (uint8_t i = 0; i < 3; i++) {
    if (ms < bestTimes[i]) {
      for (int j = 2; j > i; j--) bestTimes[j] = bestTimes[j - 1];
      bestTimes[i] = ms;
      SaveData d = {buildSig(), {bestTimes[0], bestTimes[1], bestTimes[2]}};
      EEPROM.put(0, d); EEPROM.commit();
      Serial.printf("NEW TOP-3 #%d: %lu.%02lus\n", i + 1, (unsigned long)(ms / 1000UL), (unsigned long)(ms % 1000UL / 10UL));
      break;
    }
  }
}

void endRun(State next, const char *msg, uint16_t bg, uint16_t fg) {
  state = next; waitRelease = true; hitBeeping = false;
  drawBanner(msg, bg, fg);
  drawLeaderboard();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER, OUTPUT); digitalWrite(BUZZER, HIGH);

  // Keep Wi-Fi radio active (hidden AP, 0 clients, no flash writes) to prevent power bank auto-shutoff
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setOutputPower(20.5f);
  WiFi.softAP("BuzzWire", "buzzwire1", 1, 1, 0, 100);

  EEPROM.begin(sizeof(SaveData));
  SaveData d; EEPROM.get(0, d);
  uint32_t sig = buildSig();
  if (d.sig == sig) memcpy(bestTimes, d.best, sizeof(bestTimes));
  else {
    d.sig = sig; memcpy(d.best, bestTimes, sizeof(bestTimes));
    EEPROM.put(0, d); EEPROM.commit();
  }

  tft.initR(INITR_BLACKTAB); tft.setSPISpeed(16000000); tft.setRotation(1);
  // Claim D6 (GPIO12) after tft.initR() so Hardware SPI MISO doesn't override INPUT_PULLUP
  pinMode(A_PIN, INPUT_PULLUP); pinMode(B_PIN, INPUT_PULLUP); pinMode(TRACK_PIN, INPUT_PULLUP);

  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 160, 22, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLUE); tft.setTextSize(1);
  tft.setCursor(20, 7); tft.print("BUZZ WIRE GAME");
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK); tft.setCursor(8, 66); tft.print("LIVES:");

  drawTimeMs(TOTAL_MS, true);
  drawAllHearts(5);
  drawLeaderboard();
  Serial.println("\n--- BUZZ WIRE GAME READY ---");
}

void loop() {
  unsigned long now = millis();
  updateBuzzer(now);
  updateBlipHeart(now);

  Pad &sp = startAtA ? padA : padB, &tp = startAtA ? padB : padA;
  pollPad(padA, now); pollPad(padB, now);

  if (state == IDLE || state == GAME_OVER || state == WIN) {
    if (state == GAME_OVER && (blipActive || pendingBlips)) return;
    if (!padA.low && !padB.low) waitRelease = false;
    else if (!waitRelease) {
      startAtA = padA.low;
      waitRelease = true;
      drawAllHearts(5); drawTimeMs(TOTAL_MS, true);
      drawBanner("READY - LIFT TO START", ST77XX_YELLOW, ST77XX_BLACK);
      state = ARMED;
      startBeep(80, 1, 0, now);
    }
    return;
  }

  if (state == ARMED) {
    if (!sp.low) {
      padTrk.low = false; padTrk.pend = false;
      waitRelease = false; warnMask = 0; hitBeeping = false;
      drawBanner("GO! AVOID THE WIRE!", ST77XX_ORANGE, ST77XX_BLACK);
      startMs = lastDispMs = lastHitMs = millis();
      state = PLAYING;
      startBeep(120, 1, 0, startMs);
    }
    return;
  }

  unsigned long elapsed = now - startMs;
  if (elapsed >= TOTAL_MS) {
    drawTimeMs(0, true);
    endRun(GAME_OVER, "TIME'S UP! TOUCH TO RESET", ST77XX_RED, ST77XX_WHITE);
    startBeep(600, 1, 0, now);
    return;
  }

  uint32_t remMs = TOTAL_MS - elapsed;
  if (now - lastDispMs >= 40UL) { lastDispMs = now; drawTimeMs(remMs, false); }
  for (uint8_t i = 0; i < 4; i++) {
    if (!(warnMask & (1U << i)) && remMs <= WARNS[i].ms) {
      warnMask |= (1U << i);
      drawBanner(WARNS[i].txt, WARNS[i].bg, WARNS[i].fg);
    }
  }

  if ((pollPad(padTrk, now) || now - lastHitMs >= 500UL) && padTrk.low && lives > 0) {
    lastHitMs = now;
    lives--;
    if (blipActive) pendingBlips |= 1U << lives;
    else { blipIdx = lives; blipFrame = 1; blipMs = now; blipActive = true; drawHeart(blipIdx, blipFrame); }
    hitBeeping = (lives > 0);
    startBeep(lives ? 520 : 600, 1, 0, now);
    if (lives == 0) {
      endRun(GAME_OVER, "GAME OVER - TOUCH RESET", ST77XX_RED, ST77XX_WHITE);
      return;
    }
    char msg[24];
    snprintf(msg, sizeof(msg), "WARNING: %u HEART%s LEFT!", (unsigned)lives, lives == 1 ? "" : "S");
    uint16_t bg = (lives >= 3) ? ST77XX_YELLOW : (lives == 2 ? ST77XX_ORANGE : ST77XX_RED);
    drawBanner(msg, bg, lives == 1 ? ST77XX_WHITE : ST77XX_BLACK);
  } else if (hitBeeping && !padTrk.low && now - lastHitMs >= 100UL) {
    stopBeep();
  }

  if (sp.low) {
    waitRelease = true; hitBeeping = false;
    drawAllHearts(5); drawTimeMs(TOTAL_MS, true);
    drawBanner("READY - LIFT TO START", ST77XX_YELLOW, ST77XX_BLACK);
    state = ARMED;
    return;
  }

  if (tp.low) {
    uint32_t finalMs = now - startMs;
    drawTimeMs(finalMs, true); saveScore(finalMs);
    endRun(WIN, "YOU WIN! LIFT & RESET", ST77XX_GREEN, ST77XX_BLACK);
    startBeep(90, 4, 50, now);
  }
}
