/*
 * Digital Dice (1-6, 1-in-10 Lucky Six) — NodeMCU ESP8266
 * 5161AS Common-Cathode 7-Segment (COM -> GND; 220 Ohm/segment):
 *   a: D1(5), b: D2(4), c: D5(14), d: D6(12), e: D7(13), f: D0(16), g: D8(15)
 * Roll Button: D3(0) <-> GND (release on boot) | Power: 5V -> Switch -> VIN | GND -> GND
 * (Set USE_EXACT_10_CYCLE false for independent 10% per-roll odds.)
 */

#define USE_EXACT_10_CYCLE true

const uint8_t SEG_PINS[7] = {5, 4, 14, 12, 13, 16, 15}; // a..g -> D1,D2,D5,D6,D7,D0,D8
const uint8_t ROLL_BTN_PIN = 0;                         // D3 (GPIO0)
const uint8_t DIGIT_MASK[7] = {0x40, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D}; // '-', 1..6

uint8_t rollBag[10], bagIdx = 10;
uint32_t totalRolls = 0, totalSixes = 0;
unsigned long btnDownMs = 0;
bool waitRelease = false, seeded = false;

void showMask(uint8_t mask) {
  for (uint8_t s = 0; s < 7; s++) digitalWrite(SEG_PINS[s], (mask >> s) & 1);
}

void showDigit(uint8_t v) { showMask(DIGIT_MASK[v > 6 ? 0 : v]); }

uint8_t nextOutcome() {
  if (!seeded) { randomSeed(ESP.getCycleCount() ^ analogRead(A0) ^ micros()); seeded = true; }
#if USE_EXACT_10_CYCLE
  if (bagIdx >= 10) {
    rollBag[0] = 6;
    for (uint8_t i = 1; i < 10; i++) rollBag[i] = random(1, 6);
    for (int i = 9; i > 0; i--) { int j = random(i + 1); uint8_t t = rollBag[i]; rollBag[i] = rollBag[j]; rollBag[j] = t; }
    bagIdx = 0;
  }
  return rollBag[bagIdx++];
#else
  return (random(10) == 0) ? 6 : random(1, 6);
#endif
}

bool rollPressed() {
  bool down = !digitalRead(ROLL_BTN_PIN);
  unsigned long now = millis();
  if (waitRelease) { if (!down) { waitRelease = false; btnDownMs = 0; } return false; }
  if (down) {
    if (!btnDownMs) btnDownMs = now ? now : 1;
    else if (now - btnDownMs >= 40UL) { waitRelease = true; btnDownMs = 0; return true; }
  } else btnDownMs = 0;
  return false;
}

void playRoll(uint8_t val) {
  const uint16_t delays[] = {55, 65, 80, 95, 115, 145, 180};
  uint8_t prev = 0;
  for (uint16_t d : delays) {
    uint8_t f = random(1, 7);
    if (f == prev) f = (f % 6) + 1;
    showDigit(prev = f);
    delay(d);
  }
  showDigit(val);
  if (val == 6) {
    for (uint8_t b = 0; b < 2; b++) { delay(110); showMask(0); delay(80); showDigit(6); }
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  for (uint8_t p : SEG_PINS) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  pinMode(ROLL_BTN_PIN, INPUT_PULLUP);
  showDigit(0);
  Serial.printf("\n--- DIGITAL DICE READY (%s) --- Press D3 to roll.\n",
                USE_EXACT_10_CYCLE ? "1x 6 per 10 rolls" : "10% per roll");
}

void loop() {
  if (rollPressed()) {
    uint8_t res = nextOutcome();
    totalRolls++;
    if (res == 6) totalSixes++;
    playRoll(res);
    Serial.printf("Roll #%lu", (unsigned long)totalRolls);
#if USE_EXACT_10_CYCLE
    Serial.printf(" (Cycle %u/10)", bagIdx);
#endif
    Serial.printf(" -> %u%s | Total 6s: %lu\n", res, res == 6 ? " [LUCKY 6!]" : "", (unsigned long)totalSixes);
  }
  yield();
}
