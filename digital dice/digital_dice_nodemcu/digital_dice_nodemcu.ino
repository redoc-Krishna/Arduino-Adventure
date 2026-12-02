/*
 * Digital Dice (1-6) with 1-in-10 Six Probability — NodeMCU ESP8266
 * ------------------------------------------------------------------
 * Display: 1-Digit Common-Cathode 7-Segment LED Display (e.g. 5161AS)
 *          (Common Cathode pins -> GND; each segment a..g via 220 Ohm resistor)
 *
 * Segment Pin Mapping (all boot-safe for Common-Cathode -> GND):
 *   a -> D1 (GPIO5)
 *   b -> D2 (GPIO4)
 *   c -> D5 (GPIO14)
 *   d -> D6 (GPIO12)
 *   e -> D7 (GPIO13)
 *   f -> D0 (GPIO16)
 *   g -> D8 (GPIO15)   [Onboard 10k pulldown + cathode-to-GND keeps D8 LOW at boot]
 *
 * Controls, Status LED & Power:
 *   Roll Button  -> D3 (GPIO0) <-> GND  [INPUT_PULLUP; do not hold while booting]
 *   Lucky-6 LED  -> 3V3 -> 220 Ohm -> LED (+) -> LED (-) -> D4 (GPIO2) [Active LOW]
 *                   (Blinks during roll animation and stays ON when 6 lands)
 *   Power (5V)   -> 5V Adapter (+) -> Rear ON/OFF Switch -> NodeMCU VIN
 *                   5V Adapter (-) -> NodeMCU GND
 *                   (Turn rear switch OFF and disconnect 5V adapter before USB flashing!)
 *
 * 6-Probability Logic:
 *   Standard dice gives 6 a 1/6 (~16.7%) chance.
 *   Here, a shuffled 10-roll cycle guarantees '6' appears exactly once every 10
 *   rolls (1/10 = 10% occurrence) at a random position in each 10-roll batch.
 *   Set USE_EXACT_10_CYCLE to false if you prefer independent 10% per-roll odds.
 */

#define USE_EXACT_10_CYCLE true

// Segment GPIO pins: {a, b, c, d, e, f, g}
const uint8_t SEG_PINS[7] = {
  5,   // a -> D1
  4,   // b -> D2
  14,  // c -> D5
  12,  // d -> D6
  13,  // e -> D7
  16,  // f -> D0
  15   // g -> D8
};

const uint8_t ROLL_BTN_PIN = 0;   // Momentary Roll Button -> D3 (GPIO0)
const uint8_t LUCKY_LED_PIN = 2;  // Status / Lucky-6 LED -> D4 (GPIO2, Active LOW)

const unsigned long BTN_DEBOUNCE_MS = 40UL;

// 7-segment patterns for {a, b, c, d, e, f, g} (Common Cathode: 1 = ON, 0 = OFF)
// Index 0 = '-' (idle), 1..6 = dice faces 1..6
const uint8_t DIGIT_PATTERNS[7][7] = {
  {0, 0, 0, 0, 0, 0, 1},  // 0: '-' idle dash
  {0, 1, 1, 0, 0, 0, 0},  // 1
  {1, 1, 0, 1, 1, 0, 1},  // 2
  {1, 1, 1, 1, 0, 0, 1},  // 3
  {0, 1, 1, 0, 0, 1, 1},  // 4
  {1, 0, 1, 1, 0, 1, 1},  // 5
  {1, 0, 1, 1, 1, 1, 1}   // 6
};

uint8_t rollBag[10];
uint8_t bagIndex = 10;
uint32_t totalRolls = 0;
uint32_t totalSixes = 0;

unsigned long btnDownSince = 0;
bool waitingBtnRelease = false;
bool seeded = false;

void showDigit(uint8_t val) {
  if (val > 6) val = 0;
  for (uint8_t s = 0; s < 7; s++) {
    digitalWrite(SEG_PINS[s], DIGIT_PATTERNS[val][s] ? HIGH : LOW);
  }
}

void setLuckyLed(bool on) {
  // Active LOW: 3V3 -> 220 Ohm -> LED (+) -> LED (-) -> D4
  digitalWrite(LUCKY_LED_PIN, on ? LOW : HIGH);
}

void ensureSeeded() {
  if (!seeded) {
    randomSeed(ESP.getCycleCount() ^ analogRead(A0) ^ micros());
    seeded = true;
  }
}

void refillBag() {
  // Exactly one '6' and nine uniformly random values in 1..5
  rollBag[0] = 6;
  for (uint8_t i = 1; i < 10; i++) {
    rollBag[i] = random(1, 6);  // 1..5
  }

  // Fisher-Yates shuffle so '6' lands on a random roll inside the 10-roll batch
  for (int i = 9; i > 0; i--) {
    int j = random(0, i + 1);
    uint8_t tmp = rollBag[i];
    rollBag[i] = rollBag[j];
    rollBag[j] = tmp;
  }
  bagIndex = 0;
}

uint8_t nextDiceOutcome() {
  ensureSeeded();

#if USE_EXACT_10_CYCLE
  if (bagIndex >= 10) {
    refillBag();
  }
  return rollBag[bagIndex++];
#else
  // Independent 1/10 (10%) probability per roll
  if (random(0, 10) == 0) {
    return 6;
  }
  return random(1, 6);
#endif
}

bool checkButtonPressed() {
  bool isDown = (digitalRead(ROLL_BTN_PIN) == LOW);
  unsigned long now = millis();

  if (waitingBtnRelease) {
    if (!isDown) {
      waitingBtnRelease = false;
      btnDownSince = 0;
    }
    return false;
  }

  if (isDown) {
    if (btnDownSince == 0) {
      btnDownSince = now;
    } else if (now - btnDownSince >= BTN_DEBOUNCE_MS) {
      waitingBtnRelease = true;
      btnDownSince = 0;
      return true;
    }
  } else {
    btnDownSince = 0;
  }
  return false;
}

void playRollAnimation(uint8_t finalValue) {
  const uint16_t stepDelays[] = {55, 65, 80, 95, 115, 145, 180};
  uint8_t prevFace = 0;

  for (uint8_t i = 0; i < 7; i++) {
    uint8_t fakeFace = random(1, 7);
    if (fakeFace == prevFace) {
      fakeFace = (fakeFace % 6) + 1;
    }
    prevFace = fakeFace;

    showDigit(fakeFace);
    setLuckyLed(i % 2 == 0);
    delay(stepDelays[i]);
  }

  showDigit(finalValue);

  if (finalValue == 6) {
    for (uint8_t b = 0; b < 3; b++) {
      setLuckyLed(false);
      delay(90);
      setLuckyLed(true);
      delay(90);
    }
  } else {
    setLuckyLed(false);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  for (uint8_t s = 0; s < 7; s++) {
    pinMode(SEG_PINS[s], OUTPUT);
    digitalWrite(SEG_PINS[s], LOW);
  }

  pinMode(ROLL_BTN_PIN, INPUT_PULLUP);
  pinMode(LUCKY_LED_PIN, OUTPUT);
  setLuckyLed(false);

  showDigit(0);  // Show '-' until first button press
  Serial.println("\n--- DIGITAL DICE READY (6 appears every 10 rolls) ---");
  Serial.println("Press Roll button on D3 to roll 1-6.");
}

void loop() {
  if (checkButtonPressed()) {
    uint8_t result = nextDiceOutcome();
    totalRolls++;
    if (result == 6) {
      totalSixes++;
    }

    playRollAnimation(result);

    Serial.print("Roll #");
    Serial.print(totalRolls);
#if USE_EXACT_10_CYCLE
    Serial.print(" (Cycle ");
    Serial.print(bagIndex);
    Serial.print("/10)");
#endif
    Serial.print(" -> ");
    Serial.print(result);
    if (result == 6) {
      Serial.print("  [LUCKY 6!]");
    }
    Serial.print("  | Total 6s: ");
    Serial.println(totalSixes);
  }

  yield();
}
