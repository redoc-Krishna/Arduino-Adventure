/*
 * Timed Buzz Wire Game (MAX7219 + 3 Green Life LEDs + Lift-to-Start) — NodeMCU ESP8266
 * Inspired by: https://www.youtube.com/watch?v=MsHMBPJExv0
 * -------------------------------------------------------------------------------------
 * Inputs (Wand connected to GND, INPUT_PULLUP):
 *   Start Pad  -> D1 (GPIO5)  [Rest wand to arm; timer starts when wand lifts off!]
 *   Wire Track -> D2 (GPIO4)
 *   Stop Pad   -> D5 (GPIO14)
 *
 * MAX7219 8-Digit 7-Segment Display (no external library needed):
 *   DIN -> D7 (GPIO13), CLK -> D6 (GPIO12), CS -> D0 (GPIO16)
 *   VCC -> VIN (5V) via 1N4007 diode (~4.3V), GND -> GND
 *
 * Outputs:
 *   Passive Buzzer  -> D8 (GPIO15) (+) / GND (-)
 *   3 Green Life LEDs -> Active LOW (3V3 -> 220 Ohm -> LED(+) -> LED(-) -> GPIO):
 *                        LED1: D3 (GPIO0), LED2: D4 (GPIO2), LED3: RX (GPIO3)
 *                        Starts with 3 Green LEDs ON; 1 LED turns OFF per wire touch.
 */

#include <EEPROM.h>

const uint8_t START_PIN = 5, TRACK_PIN = 4, STOP_PIN = 14;
const uint8_t MAX_DIN = 13, MAX_CLK = 12, MAX_CS = 16, BUZZER = 15;
const uint8_t LIFE_LEDS[3] = {0, 2, 3}; // D3, D4, RX (Active LOW Green LEDs)

enum State { IDLE, ARMED, PLAYING, GAME_OVER, WIN };
State state = IDLE;

uint8_t lives = 3;
unsigned long startMs = 0, lastDispMs = 0, armMs = 0, liftMs = 0;
bool trackLatched = false, trackChanging = false, stopPending = false;
unsigned long trackChangeMs = 0, stopPressMs = 0;
uint32_t bestTimes[3] = {999999, 999999, 999999};

void maxSend(uint8_t reg, uint8_t data) {
  digitalWrite(MAX_CS, LOW);
  shiftOut(MAX_DIN, MAX_CLK, MSBFIRST, reg);
  shiftOut(MAX_DIN, MAX_CLK, MSBFIRST, data);
  digitalWrite(MAX_CS, HIGH);
}

void showTimeMs(uint32_t ms) {
  if (ms > 99990UL) ms = 99990UL;
  uint32_t cs = ms / 10;
  maxSend(1, cs % 10);
  maxSend(2, (cs / 10) % 10);
  maxSend(3, ((cs / 100) % 10) | 0x80);
  maxSend(4, (cs / 1000) % 10);
  for (uint8_t d = 5; d <= 8; d++) maxSend(d, 0x0F);
}

void setLives(uint8_t count) {
  lives = count;
  for (uint8_t i = 0; i < 3; i++) digitalWrite(LIFE_LEDS[i], (i < lives) ? LOW : HIGH);
}

void saveScore(uint32_t ms) {
  for (uint8_t i = 0; i < 3; i++) {
    if (ms < bestTimes[i]) {
      for (int j = 2; j > i; j--) bestTimes[j] = bestTimes[j - 1];
      bestTimes[i] = ms;
      EEPROM.write(0, 0xB2); EEPROM.put(4, bestTimes); EEPROM.commit();
      Serial.printf("NEW HIGH SCORE #%d: %.2fs!\n", i + 1, ms / 1000.0);
      break;
    }
  }
}

void beep(uint16_t ms) { digitalWrite(BUZZER, LOW); delay(ms); digitalWrite(BUZZER, HIGH); }

void setup() {
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
  pinMode(START_PIN, INPUT_PULLUP); pinMode(TRACK_PIN, INPUT_PULLUP); pinMode(STOP_PIN, INPUT_PULLUP);
  pinMode(MAX_DIN, OUTPUT); pinMode(MAX_CLK, OUTPUT); pinMode(MAX_CS, OUTPUT); digitalWrite(MAX_CS, HIGH);
  pinMode(BUZZER, OUTPUT); digitalWrite(BUZZER, HIGH); // MH-FMD Active LOW -> HIGH=OFF
  for (uint8_t p : LIFE_LEDS) { pinMode(p, OUTPUT); digitalWrite(p, LOW); } // All 3 Green LEDs ON

  maxSend(0x0F, 0x00); maxSend(0x09, 0xFF); maxSend(0x0A, 0x07); maxSend(0x0B, 0x07);
  showTimeMs(0); maxSend(0x0C, 0x01);

  EEPROM.begin(32);
  if (EEPROM.read(0) == 0xB2) EEPROM.get(4, bestTimes);
  Serial.println("\n--- BUZZ WIRE READY --- Rest wand on START, then lift off to begin!");
}

void loop() {
  unsigned long now = millis();

  if (state == IDLE || state == GAME_OVER || state == WIN) {
    if (digitalRead(START_PIN) == LOW) {
      if (!armMs) armMs = now ? now : 1;
      else if (now - armMs >= 30UL) {
        armMs = 0;
        if (digitalRead(STOP_PIN) == LOW) { beep(150); return; }
        setLives(3);
        showTimeMs(0);
        liftMs = 0;
        state = ARMED;
        beep(80);
        Serial.println("ARMED! Lift wand off START pad to start timer...");
      }
    } else armMs = 0;
    yield(); return;
  }

  if (state == ARMED) {
    if (digitalRead(START_PIN) == HIGH) {
      if (!liftMs) liftMs = now ? now : 1;
      else if (now - liftMs >= 20UL) {
        if (digitalRead(STOP_PIN) == LOW) { beep(150); liftMs = 0; return; }
        liftMs = 0;
        startMs = lastDispMs = millis();
        trackLatched = false; trackChanging = false; stopPending = false;
        state = PLAYING;
        beep(100);
        Serial.println("GO! Guide loop to STOP pad (3 Green lives)!");
      }
    } else liftMs = 0;
    yield(); return;
  }

  // PLAYING state
  if (now - lastDispMs >= 30UL) { lastDispMs = now; showTimeMs(now - startMs); }

  bool trackLow = (digitalRead(TRACK_PIN) == LOW);
  if (trackLow != trackLatched) {
    if (!trackChanging) { trackChanging = true; trackChangeMs = now; }
    else if (now - trackChangeMs >= 30UL) {
      trackLatched = trackLow; trackChanging = false;
      if (trackLatched && lives > 0) {
        setLives(lives - 1);
        Serial.printf("BUZZ! Lives left: %u/3\n", lives);
        if (lives == 0) {
          state = GAME_OVER;
          beep(600);
          Serial.println("GAME OVER (0 lives)! Rest wand on START & lift to retry.");
          return;
        }
        beep(180);
      }
    }
  } else trackChanging = false;

  if (digitalRead(STOP_PIN) == LOW) {
    if (!stopPending) { stopPending = true; stopPressMs = now; }
    else if (now - stopPressMs >= 30UL) {
      stopPending = false;
      uint32_t finalMs = min((uint32_t)(now - startMs), (uint32_t)99990UL);
      state = WIN;
      showTimeMs(finalMs);
      saveScore(finalMs);
      Serial.printf("FINISHED in %.2fs!\n", finalMs / 1000.0);
      for (int d : {90, 90, 90, 180}) { beep(d); delay(50); }
      digitalWrite(BUZZER, HIGH);
      Serial.println("Rest wand on START & lift to play again.");
    }
  } else stopPending = false;

  yield();
}
