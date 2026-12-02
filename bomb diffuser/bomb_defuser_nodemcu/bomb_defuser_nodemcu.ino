/*
 * Bomb Diffuser Game (1-Minute Timer, 4 Wires, START Button, Red/Green LEDs)
 * Board: NodeMCU ESP8266 (NodeMCU 1.0 ESP-12E Module)
 * ----------------------------------------------------------------------
 * Wiring (Covered Breadboard + F-M Risers + Top M-M Ejectable Loops):
 *   4 Defuse Wires (boot-safe INPUT_PULLUP pins):
 *     NodeMCU Pin (D1, D2, D5, D6) on Breadboard
 *       -> Female-to-Male (F-M) Jumper (Male in breadboard, Female socket at lid)
 *       -> [Top Pullable / Cuttable Male-to-Male (M-M) Wire Loop]
 *       -> Female-to-Male (F-M) Jumper (Female socket at lid, Male in breadboard GND)
 *       -> NodeMCU GND
 *
 *   Momentary START Push-Button:
 *     One terminal -> NodeMCU D7 (GPIO13)  [INPUT_PULLUP]
 *     Other terminal -> NodeMCU GND
 *
 *   Piezo Buzzer (passive recommended for distinct tick/win/alarm tones):
 *     Buzzer (+) -> NodeMCU D8 (GPIO15)  [Has onboard 10k pulldown; safe & silent at boot]
 *     Buzzer (-) -> NodeMCU GND
 *
 *   2 Simple Status LEDs (ACTIVE = Red, DEACTIVATED = Green):
 *     Red LED:   NodeMCU D0 (GPIO16) -> 220 ohm resistor -> Red LED (+) -> GND  (Active HIGH)
 *     Green LED: NodeMCU 3V3 -> 220 ohm resistor -> Green LED (+) -> LED (-) -> D4 (GPIO2)
 *                (Wired Active LOW so D4 stays pulled HIGH and boots reliably!)
 *
 *   Hidden Lithium-Ion Power (18650 + TP4056 w/ protection + Rear Switch + 5V Boost):
 *     TP4056 OUT+ -> Rear Master Power Switch -> 5V Boost IN+ -> 5V OUT (+) -> NodeMCU VIN
 *     TP4056 OUT- -> 5V Boost IN- -> 5V OUT (-) -> NodeMCU GND
 *     (Keep battery hidden inside box with only TP4056 USB charge port & rear switch exposed.
 *      Turn rear master switch OFF before plugging NodeMCU into PC USB to upload code.)
 *
 * IMPORTANT ESP8266 BOOT NOTE:
 *   Never connect grounded wires directly to D3 (GPIO0) or D4 (GPIO2).
 */

// True = passive piezo buzzer (distinct frequencies for ticks, victory chime, and siren).
// False = active buzzer (fixed-pitch ON/OFF beeps).
#define USE_PASSIVE_BUZZER true

// Strictly 4 boot-safe GPIO pins with internal INPUT_PULLUP support:
const uint8_t WIRE_PINS[4] = {
  5,   // Wire 1 (W1) -> NodeMCU D1 (GPIO5)
  4,   // Wire 2 (W2) -> NodeMCU D2 (GPIO4)
  14,  // Wire 3 (W3) -> NodeMCU D5 (GPIO14)
  12   // Wire 4 (W4) -> NodeMCU D6 (GPIO12)
};
const uint8_t NUM_WIRES = 4;

const uint8_t START_BUTTON_PIN = 13;  // Momentary push-button -> NodeMCU D7 (GPIO13)
const uint8_t BUZZER_PIN = 15;        // Piezo buzzer -> NodeMCU D8 (GPIO15)
const uint8_t RED_LED_PIN = 16;       // Bomb ACTIVE Red LED -> NodeMCU D0 (GPIO16, Active HIGH)
const uint8_t GREEN_LED_PIN = 2;      // Deactivated Green LED -> NodeMCU D4 (GPIO2, Active LOW)

const unsigned long TIMER_DURATION_MS = 60000UL;  // 1 minute (60 seconds)
const unsigned long WIRE_DEBOUNCE_MS = 30UL;      // Filters wire contact chatter
const unsigned long BTN_DEBOUNCE_MS = 40UL;       // Filters push-button bounce

enum GameState {
  STATE_WAIT_WIRES,
  STATE_READY,
  STATE_COUNTDOWN,
  STATE_GAME_OVER
};

GameState state = STATE_WAIT_WIRES;
uint8_t safeWireIndex = 0;

unsigned long startMillis = 0;
unsigned long lastSecondPrint = 999;
unsigned long lastBeepMillis = 0;
unsigned long lastStatusPrint = 0;
unsigned long wiresStableSince = 0;
unsigned long btnPressedSince = 0;
bool waitingBtnRelease = false;
unsigned long wireOpenSince[4] = {0};

void beepTone(unsigned int freqHz, unsigned long durationMs) {
#if USE_PASSIVE_BUZZER
  tone(BUZZER_PIN, freqHz, durationMs);
#else
  digitalWrite(BUZZER_PIN, HIGH);
  delay(durationMs);
  digitalWrite(BUZZER_PIN, LOW);
#endif
}

void stopBuzzer() {
#if USE_PASSIVE_BUZZER
  noTone(BUZZER_PIN);
#endif
  digitalWrite(BUZZER_PIN, LOW);
}

void setRedLed(bool on) {
  digitalWrite(RED_LED_PIN, on ? HIGH : LOW);
}

void setGreenLed(bool on) {
  // Wired active LOW from 3V3 -> 220 ohm -> Green LED -> D4 (GPIO2)
  digitalWrite(GREEN_LED_PIN, on ? LOW : HIGH);
}

bool allWiresConnected() {
  for (uint8_t i = 0; i < NUM_WIRES; i++) {
    // INPUT_PULLUP: LOW = wire connected to GND, HIGH = wire pulled/cut
    if (digitalRead(WIRE_PINS[i]) == HIGH) {
      return false;
    }
  }
  return true;
}

// Returns true once on a debounced START button press (waits for release)
bool checkStartButtonPressed() {
  bool isDown = (digitalRead(START_BUTTON_PIN) == LOW);
  unsigned long now = millis();

  if (waitingBtnRelease) {
    if (!isDown) {
      waitingBtnRelease = false;
      btnPressedSince = 0;
    }
    return false;
  }

  if (isDown) {
    if (btnPressedSince == 0) {
      btnPressedSince = now;
    } else if (now - btnPressedSince >= BTN_DEBOUNCE_MS) {
      waitingBtnRelease = true;
      btnPressedSince = 0;
      return true;
    }
  } else {
    btnPressedSince = 0;
  }
  return false;
}

void startCountdownRound() {
  // Seed random generator at the exact human button-press moment
  randomSeed(ESP.getCycleCount() ^ analogRead(A0) ^ micros());
  safeWireIndex = random(0, NUM_WIRES);

  for (uint8_t i = 0; i < NUM_WIRES; i++) {
    wireOpenSince[i] = 0;
  }

  // Red LED ON (Bomb ACTIVE), Green LED OFF
  setGreenLed(false);
  setRedLed(true);

  // Armed confirmation double-chirp
  beepTone(1500, 120);
  delay(160);
  beepTone(2000, 180);
  delay(200);

  startMillis = millis();
  lastBeepMillis = startMillis;
  lastSecondPrint = 999;
  state = STATE_COUNTDOWN;

  Serial.println("\n>>> BOMB ACTIVE! 60-SECOND COUNTDOWN STARTED! <<<");
  // Uncomment ONLY during testing to reveal the secret safe wire:
  // Serial.print("[DEBUG] Safe wire is W");
  // Serial.println(safeWireIndex + 1);
}

void triggerDefused(uint8_t wireIdx) {
  state = STATE_GAME_OVER;
  stopBuzzer();

  // Switch indicators: Red OFF, Green SOLID ON (DEACTIVATED)
  setRedLed(false);
  setGreenLed(true);

  Serial.print("\n>>> WIRE W");
  Serial.print(wireIdx + 1);
  Serial.println(" PULLED — BOMB SUCCESSFULLY DEACTIVATED! <<<");

  // Distinct ascending victory chime
  const unsigned int notes[] = {523, 659, 784, 1047};
  for (uint8_t i = 0; i < 4; i++) {
    beepTone(notes[i], 140);
    delay(170);
  }
  stopBuzzer();
  Serial.println("Replug all 4 wires and press START button to play again.");
}

void triggerExplosion(const char* reason) {
  state = STATE_GAME_OVER;
  stopBuzzer();
  setGreenLed(false);

  Serial.print("\n>>> BOOM! ");
  Serial.print(reason);
  Serial.println(" <<<");

  // Distinct explosion siren + rapid Red LED flash
  for (int i = 0; i < 16; i++) {
    setRedLed(i % 2 == 0);
#if USE_PASSIVE_BUZZER
    tone(BUZZER_PIN, (i % 2 == 0) ? 1200 : 420, 180);
#else
    digitalWrite(BUZZER_PIN, (i % 2 == 0) ? HIGH : LOW);
#endif
    delay(200);
  }
  stopBuzzer();
  setRedLed(true);  // Stay solid Red to indicate failed/detonated state
  Serial.println("Replug all 4 wires and press START button to play again.");
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(RED_LED_PIN, OUTPUT);
  setRedLed(false);

  pinMode(GREEN_LED_PIN, OUTPUT);
  setGreenLed(false);

  pinMode(START_BUTTON_PIN, INPUT_PULLUP);
  for (uint8_t i = 0; i < NUM_WIRES; i++) {
    pinMode(WIRE_PINS[i], INPUT_PULLUP);
  }

  Serial.println("\n--- 4-WIRE BOMB DIFFUSER READY ---");
  Serial.println("Plug in all 4 M-M jumper wires, then press START button.");
}

void loop() {
  unsigned long now = millis();

  if (state == STATE_WAIT_WIRES) {
    if (allWiresConnected()) {
      if (wiresStableSince == 0) {
        wiresStableSince = now;
      } else if (now - wiresStableSince >= 300UL) {
        state = STATE_READY;
        beepTone(1200, 90);
        delay(100);
        Serial.println("All 4 wires seated! Press START button to activate 60s timer.");
      }
    } else {
      wiresStableSince = 0;
      if (now - lastStatusPrint >= 2000UL) {
        lastStatusPrint = now;
        Serial.print("Waiting on wires:");
        for (uint8_t i = 0; i < NUM_WIRES; i++) {
          if (digitalRead(WIRE_PINS[i]) == HIGH) {
            Serial.print(" W");
            Serial.print(i + 1);
          }
        }
        Serial.println();
      }
    }
    yield();
    return;
  }

  if (state == STATE_READY) {
    if (!allWiresConnected()) {
      wiresStableSince = 0;
      state = STATE_WAIT_WIRES;
      Serial.println("Wire disconnected before start — replug all 4 wires.");
      return;
    }

    if (checkStartButtonPressed()) {
      startCountdownRound();
    }
    yield();
    return;
  }

  if (state == STATE_GAME_OVER) {
    if (checkStartButtonPressed()) {
      if (allWiresConnected()) {
        startCountdownRound();
      } else {
        Serial.println("Replug all 4 wires before pressing START!");
        beepTone(400, 150);
        delay(160);
      }
    }
    yield();
    return;
  }

  // --- STATE_COUNTDOWN (Bomb ACTIVE) ---
  unsigned long elapsed = now - startMillis;

  // 1. Check 1-minute timeout
  if (elapsed >= TIMER_DURATION_MS) {
    triggerExplosion("TIME EXPIRED (00:00)!");
    return;
  }

  unsigned long remainingMs = TIMER_DURATION_MS - elapsed;
  unsigned long remainingSec = (remainingMs + 999UL) / 1000UL;

  if (remainingSec != lastSecondPrint) {
    lastSecondPrint = remainingSec;
    Serial.print("Time left: ");
    if (remainingSec < 10) Serial.print("0");
    Serial.print(remainingSec);
    Serial.println("s");
  }

  // 2. Dynamic accelerating countdown tick cadence + Red LED blink pulse
  unsigned long beepInterval = 1000UL;
  unsigned int beepFreq = 1900;
  if (remainingSec <= 5) {
    beepInterval = 250UL;
    beepFreq = 2500;
  } else if (remainingSec <= 15) {
    beepInterval = 500UL;
    beepFreq = 2200;
  }

  if (now - lastBeepMillis >= beepInterval) {
    lastBeepMillis = now;
    setRedLed(false);
    beepTone(beepFreq, 70);
    delay(75);
    setRedLed(true);
  }

  // 3. Poll all 4 wires with contact debounce
  for (uint8_t i = 0; i < NUM_WIRES; i++) {
    if (digitalRead(WIRE_PINS[i]) == HIGH) {
      if (wireOpenSince[i] == 0) {
        wireOpenSince[i] = now;
      } else if (now - wireOpenSince[i] >= WIRE_DEBOUNCE_MS) {
        if (i == safeWireIndex) {
          triggerDefused(i);
        } else {
          Serial.print("Wrong wire pulled: W");
          Serial.println(i + 1);
          triggerExplosion("WRONG WIRE CUT!");
        }
        return;
      }
    } else {
      wireOpenSince[i] = 0;
    }
  }

  yield();
}
