/*
 * Timed Buzz Wire Game (with Top-3 High Scores) — NodeMCU ESP8266
 * Inspired by: https://www.youtube.com/watch?v=MsHMBPJExv0
 * ------------------------------------------------------------------
 * Inputs (Wand connected to GND, INPUT_PULLUP):
 *   Start Pad  -> D1 (GPIO5)
 *   Wire Track -> D2 (GPIO4)
 *   Stop Pad   -> D5 (GPIO14)
 *
 * MAX7219 8-Digit 7-Segment Display (no external library needed):
 *   DIN -> D7 (GPIO13), CLK -> D6 (GPIO12), CS -> D0 (GPIO16), VCC -> VIN (5V) via 1N4007 diode (~4.3V), GND -> GND
 *
 * Outputs:
 *   Passive Buzzer  -> D8 (GPIO15) (+) / GND (-)
 *   3 Strike LEDs   -> Active LOW (3V3 -> 220 ohm -> LED(+) -> LED(-) -> GPIO):
 *                      LED1: D3 (GPIO0), LED2: D4 (GPIO2), LED3: RX (GPIO3)
 */

#include <EEPROM.h>

const uint8_t START_PIN = 5, TRACK_PIN = 4, STOP_PIN = 14;
const uint8_t MAX_DIN = 13, MAX_CLK = 12, MAX_CS = 16;
const uint8_t BUZZER = 15;
const uint8_t STRIKE_LEDS[3] = {0, 2, 3};  // D3, D4, RX (Active LOW)

enum State { IDLE, PLAYING, GAME_OVER, WIN };
State state = IDLE;

uint8_t strikes = 0;
unsigned long startMs = 0, lastDispMs = 0;
bool trackLatched = false, trackChanging = false;
unsigned long trackChangeMs = 0;
bool stopPending = false;
unsigned long stopPressMs = 0;
uint32_t bestTimes[3] = {999999, 999999, 999999};

void maxSend(uint8_t reg, uint8_t data) {
  digitalWrite(MAX_CS, LOW);
  shiftOut(MAX_DIN, MAX_CLK, MSBFIRST, reg);
  shiftOut(MAX_DIN, MAX_CLK, MSBFIRST, data);
  digitalWrite(MAX_CS, HIGH);
}

void showTimeMs(uint32_t ms) {
  if (ms > 99990UL) ms = 99990UL;
  uint32_t cs = ms / 10; // centiseconds (SS.cc, max 99.99)
  maxSend(1, cs % 10);
  maxSend(2, (cs / 10) % 10);
  maxSend(3, ((cs / 100) % 10) | 0x80); // decimal point
  maxSend(4, (cs / 1000) % 10);
  for (uint8_t d = 5; d <= 8; d++) maxSend(d, 0x0F); // blank upper digits
}

void maxInit() {
  maxSend(0x0F, 0x00); // Display test off
  maxSend(0x09, 0xFF); // Code B decode for all 8 digits
  maxSend(0x0A, 0x07); // Medium brightness
  maxSend(0x0B, 0x07); // Scan all 8 digits
  showTimeMs(0);       // Zero/blank digits before turning display on
  maxSend(0x0C, 0x01); // Normal operation
}

void setStrikes(uint8_t count) {
  for (uint8_t i = 0; i < 3; i++) {
    digitalWrite(STRIKE_LEDS[i], (i < count) ? LOW : HIGH);
  }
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
  pinMode(MAX_DIN, OUTPUT); pinMode(MAX_CLK, OUTPUT); pinMode(MAX_CS, OUTPUT);
  digitalWrite(MAX_CS, HIGH);
  pinMode(BUZZER, OUTPUT); digitalWrite(BUZZER, LOW);
  for (uint8_t p : STRIKE_LEDS) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }

  maxInit();
  loadScores();
  showTimeMs(0);
  Serial.println("\n--- BUZZ WIRE GAME READY --- Touch START pad with wand!");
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
        showTimeMs(0);
        state = PLAYING;
        tone(BUZZER, 1500, 120);
        Serial.println("GO! Navigate to STOP pad (max 2 touches)!");
      }
    }
    yield();
    return;
  }

  // PLAYING state
  if (now - lastDispMs >= 30) {
    lastDispMs = now;
    showTimeMs(now - startMs);
  }

  // Edge-triggered + 30ms debounced wire track touch (require release before next strike)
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
      showTimeMs(finalMs);
      Serial.printf("FINISHED in %.2fs!\n", finalMs / 1000.0);
      saveScore(finalMs);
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
