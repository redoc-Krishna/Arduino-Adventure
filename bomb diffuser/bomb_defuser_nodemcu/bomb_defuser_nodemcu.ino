/*
 * Bomb Diffuser (60s Timer, 4 Wires, START Button, Red/Green LEDs, TM1637) - NodeMCU ESP8266
 * Wires W1-W4: D1(5), D2(4), D5(14), D6(12) <-> GND | START: D7(13) <-> GND | Buzzer: D8(15)
 * LEDs: Red -> D0(16) -> 220R -> GND | Green (Active LOW): 3V3 -> 220R -> D4(2)
 * TM1637 Timer: CLK -> D3(0), DIO -> RX(3), VCC -> 3V3, GND -> GND
 * Power: 5V Adapter (+) -> Switch -> VIN | (-) -> GND (Turn OFF & unplug RX/VIN before USB flash)
 */

const uint8_t WIRES[4] = {5, 4, 14, 12};
const uint8_t BTN = 13, BUZZER = 15, RED_LED = 16, GREEN_LED = 2, TM_CLK = 0, TM_DIO = 3;
const uint8_t DIGITS[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};

bool active = false;
uint8_t safeWire = 0;
int lastSec = -1;
unsigned long startMs = 0, lastBeepMs = 0, beepOffMs = 0, openSince[4] = {0};

void tmDelay() { delayMicroseconds(5); }
void tmStart() { digitalWrite(TM_DIO, LOW); tmDelay(); }
void tmStop()  { digitalWrite(TM_DIO, LOW); tmDelay(); digitalWrite(TM_CLK, HIGH); tmDelay(); digitalWrite(TM_DIO, HIGH); tmDelay(); }

void tmWrite(uint8_t b) {
  for (uint8_t i = 0; i < 8; i++, b >>= 1) {
    digitalWrite(TM_CLK, LOW); tmDelay();
    digitalWrite(TM_DIO, b & 1); tmDelay();
    digitalWrite(TM_CLK, HIGH); tmDelay();
  }
  digitalWrite(TM_CLK, LOW); digitalWrite(TM_DIO, LOW); pinMode(TM_DIO, INPUT); tmDelay();
  digitalWrite(TM_CLK, HIGH); tmDelay();
  digitalWrite(TM_CLK, LOW); tmDelay(); pinMode(TM_DIO, OUTPUT);
}

void tmShow(int sec, bool colon = true) {
  uint8_t d[4] = {DIGITS[sec / 600], (uint8_t)(DIGITS[(sec / 60) % 10] | (colon ? 0x80 : 0)), DIGITS[(sec % 60) / 10], DIGITS[sec % 10]};
  tmStart(); tmWrite(0x40); tmStop();
  tmStart(); tmWrite(0xc0); for (uint8_t v : d) tmWrite(v); tmStop();
  tmStart(); tmWrite(0x8a); tmStop();
}

void setLeds(bool red, bool green) {
  digitalWrite(RED_LED, red);
  digitalWrite(GREEN_LED, !green); // Active LOW
}

bool allClosed() {
  for (uint8_t p : WIRES) if (digitalRead(p)) return false;
  return true;
}

bool startPressed() {
  if (digitalRead(BTN)) return false;
  delay(40);
  if (digitalRead(BTN)) return false;
  while (!digitalRead(BTN)) yield();
  return true;
}

void beep(uint16_t ms) { digitalWrite(BUZZER, LOW); delay(ms); digitalWrite(BUZZER, HIGH); }

void endGame(bool won, const char* msg) {
  active = false;
  beepOffMs = 0;
  digitalWrite(BUZZER, HIGH);
  setLeds(!won, won);
  if (!won) tmShow(0);
  Serial.println(msg);
  if (won) {
    for (int d : {90, 90, 90, 180}) { beep(d); delay(60); }
  } else {
    for (int i = 0; i < 16; i++) { setLeds(!(i & 1), false); beep(140); delay(60); }
    setLeds(true, false);
  }
  digitalWrite(BUZZER, HIGH);
  Serial.println("Replug all 4 wires and press START to replay.");
}

void setup() {
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
  for (uint8_t p : {TM_CLK, TM_DIO, BUZZER, RED_LED, GREEN_LED}) pinMode(p, OUTPUT);
  digitalWrite(TM_CLK, HIGH); digitalWrite(TM_DIO, HIGH); digitalWrite(BUZZER, HIGH); // MH-FMD Active LOW -> HIGH=OFF
  pinMode(BTN, INPUT_PULLUP);
  for (uint8_t p : WIRES) pinMode(p, INPUT_PULLUP);
  setLeds(false, false);
  tmShow(60);
  Serial.println("\nPlug all 4 wires, then press START.");
}

void loop() {
  unsigned long now = millis();
  if (!active) {
    if (startPressed()) {
      if (!allClosed()) { beep(150); Serial.println("Plug in all 4 wires first!"); return; }
      randomSeed(ESP.getCycleCount() ^ analogRead(A0) ^ micros());
      safeWire = random(4);
      memset(openSince, 0, sizeof(openSince));
      setLeds(true, false);
      beep(150); delay(50);
      startMs = lastBeepMs = millis(); beepOffMs = 0; lastSec = -1; active = true;
      Serial.println("BOMB ACTIVE! 60s countdown started.");
    }
    yield(); return;
  }

  unsigned long elapsed = now - startMs;
  if (elapsed >= 60000UL) { endGame(false, "BOOM! TIME UP!"); return; }

  int secLeft = (60000UL - elapsed + 999UL) / 1000UL;
  if (secLeft != lastSec) { lastSec = secLeft; tmShow(secLeft); Serial.printf("Time: %02ds\n", secLeft); }

  unsigned long interval = (secLeft <= 5) ? 250UL : (secLeft <= 15 ? 500UL : 1000UL);
  if (now - lastBeepMs >= interval) {
    lastBeepMs = now; setLeds(false, false);
    digitalWrite(BUZZER, LOW); // MH-FMD Active LOW ON
    beepOffMs = now + 75UL;
  }
  if (beepOffMs && (long)(now - beepOffMs) >= 0) { beepOffMs = 0; digitalWrite(BUZZER, HIGH); setLeds(true, false); }

  for (uint8_t i = 0; i < 4; i++) {
    if (digitalRead(WIRES[i])) {
      if (!openSince[i]) openSince[i] = now ? now : 1;
      else if (now - openSince[i] >= 30UL) { endGame(i == safeWire, i == safeWire ? "DEACTIVATED! YOU WIN!" : "BOOM! WRONG WIRE!"); return; }
    } else openSince[i] = 0;
  }
  yield();
}
