/*
 * Bomb Diffuser (1-Min Timer, 4 Wires, START Button, Red/Green LEDs) - NodeMCU ESP8266
 * Wires W1-W4 : D1(5), D2(4), D5(14), D6(12) -> F-M -> Top M-M loops -> GND
 * START Button: D7(13) <-> GND | Passive Buzzer: D8(15) | Red: D0(16) | Green: D4(2, from 3V3)
 * Power       : 5V Adapter (+) -> Rear ON/OFF Switch -> VIN | (-) -> GND
 */

const uint8_t WIRES[4] = {5, 4, 14, 12};
const uint8_t BTN = 13, BUZZER = 15, RED_LED = 16, GREEN_LED = 2;

bool active = false;
uint8_t safeWire = 0;
int lastSec = -1;
unsigned long startMs = 0, lastBeepMs = 0, openSince[4] = {0};

void setLeds(bool redOn, bool greenOn) {
  digitalWrite(RED_LED, redOn);
  digitalWrite(GREEN_LED, !greenOn);  // Active LOW: 3V3 -> 220 ohm -> LED -> D4
}

bool allClosed() {
  for (uint8_t i = 0; i < 4; i++) if (digitalRead(WIRES[i])) return false;
  return true;
}

bool startPressed() {
  if (digitalRead(BTN) == HIGH) return false;
  delay(40);
  if (digitalRead(BTN) == HIGH) return false;
  while (digitalRead(BTN) == LOW) yield();
  return true;
}

void endGame(bool won, const char* msg) {
  active = false;
  noTone(BUZZER);
  setLeds(!won, won);
  Serial.println(msg);

  if (won) {
    const int chime[] = {523, 659, 784, 1047};
    for (int f : chime) { tone(BUZZER, f, 140); delay(170); }
  } else {
    for (int i = 0; i < 16; i++) {
      setLeds(i % 2 == 0, false);
      tone(BUZZER, (i % 2 == 0) ? 1200 : 420, 180);
      delay(200);
    }
    setLeds(true, false);
  }
  noTone(BUZZER);
  digitalWrite(BUZZER, LOW);
  Serial.println("Replug all 4 wires and press START to replay.");
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);
  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BTN, INPUT_PULLUP);
  for (uint8_t p : WIRES) pinMode(p, INPUT_PULLUP);
  setLeds(false, false);
  Serial.println("\nPlug all 4 wires, then press START.");
}

void loop() {
  unsigned long now = millis();

  if (!active) {
    if (startPressed()) {
      if (!allClosed()) {
        Serial.println("Plug in all 4 wires first!");
        tone(BUZZER, 400, 150);
        return;
      }
      randomSeed(ESP.getCycleCount() ^ analogRead(A0) ^ micros());
      safeWire = random(4);
      memset(openSince, 0, sizeof(openSince));
      setLeds(true, false);
      tone(BUZZER, 1800, 150);
      delay(200);
      startMs = lastBeepMs = millis();
      lastSec = -1;
      active = true;
      Serial.println("BOMB ACTIVE! 60s countdown started.");
    }
    yield();
    return;
  }

  unsigned long elapsed = now - startMs;
  if (elapsed >= 60000UL) { endGame(false, "BOOM! TIME UP!"); return; }

  int secLeft = (60000UL - elapsed + 999UL) / 1000UL;
  if (secLeft != lastSec) { lastSec = secLeft; Serial.printf("Time: %02ds\n", secLeft); }

  unsigned long interval = (secLeft <= 5) ? 250UL : (secLeft <= 15 ? 500UL : 1000UL);
  unsigned int freq = (secLeft <= 5) ? 2500 : (secLeft <= 15 ? 2200 : 1900);
  if (now - lastBeepMs >= interval) {
    lastBeepMs = now;
    setLeds(false, false);
    tone(BUZZER, freq, 70);
    delay(75);
    setLeds(true, false);
  }

  for (uint8_t i = 0; i < 4; i++) {
    if (digitalRead(WIRES[i]) == HIGH) {
      if (!openSince[i]) openSince[i] = now;
      else if (now - openSince[i] >= 30UL) {
        endGame(i == safeWire, i == safeWire ? "DEACTIVATED! YOU WIN!" : "BOOM! WRONG WIRE!");
        return;
      }
    } else {
      openSince[i] = 0;
    }
  }
  yield();
}
