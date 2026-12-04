# Bomb Diffuser Game (NodeMCU ESP8266)

A 4-wire, 1-minute countdown bomb-defusal prop built around a **NodeMCU ESP8266**, concealed inside a finished enclosure with top-ejectable jumper wire bridges, a **TM1637 4-digit countdown timer**, distinct passive-buzzer sound cues, two status LEDs, and direct 5V adapter power.

![Bomb Diffuser Prototype](bomb_diffuser_concept.jpg)

---

## How It Works

1. Flip the **rear ON/OFF switch** ON with all four colored Male-to-Male (`M–M`) wire loops (`W1–W4`) plugged into the top sockets.
2. Press the momentary **`START`** push-button to lock in a freshly randomized safe wire (`0–3`), light the **Red `ACTIVE`** LED, and start the **60-second countdown**.
3. The passive piezo buzzer ticks once per second (`1900 Hz`), speeding up at `≤15s` (`0.5s`, `2200 Hz`) and `≤5s` (`0.25s`, `2500 Hz`).
4. Pull/eject the top `M–M` wire loops:
   - **Safe wire pulled:** Plays an ascending 4-note victory chime (`523 → 659 → 784 → 1047 Hz`) and turns on the **Green `DEACTIVATED`** LED.
   - **Wrong wire pulled or time reaches `00:00`:** Fires an alternating siren (`1200 ↔ 420 Hz`) and flashes the **Red** LED.
5. Replug all 4 `M–M` loops and press **`START`** again to begin a new round.

```mermaid
flowchart TD
    A[Rear Switch ON] --> B{All 4 wires LOW?}
    B -- Yes --> C[Press START Button D7]
    C --> D["Pick safeWire = random(0, 4)<br/>Red ACTIVE LED ON"]
    D --> E[60s Countdown + Accelerating Beeps]
    E --> F{Time == 00:00?}
    F -- Yes --> X[BOOM: Siren + Flash Red LED]
    F -- No --> G{Any Wire HIGH >= 30ms?}
    G -- No --> E
    G -- Yes --> H{Pulled == safeWire?}
    H -- Yes --> W[DEACTIVATED: Chime + Green LED]
    H -- No --> X
```

---

## Project Files

- Sketch: [`bomb_defuser_nodemcu/bomb_defuser_nodemcu.ino`](bomb_defuser_nodemcu/bomb_defuser_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Wiring Guide: [`connections.txt`](connections.txt)
- Circuit Diagram: [`bomb_diffuser_circuit.png`](bomb_diffuser_circuit.png)

---

## Pinout & Connections

![Bomb Diffuser Circuit Diagram](bomb_diffuser_circuit.png)

| Component | NodeMCU Pin | Connection Details |
| :--- | :--- | :--- |
| **Wire 1 (`W1`)** | `D1` (`GPIO5`) | `D1` → F–M riser → Top `W1` socket → `M–M` loop → Top `GND` socket → F–M riser → `GND` |
| **Wire 2 (`W2`)** | `D2` (`GPIO4`) | `D2` → F–M riser → Top `W2` socket → `M–M` loop → Top `GND` socket → F–M riser → `GND` |
| **Wire 3 (`W3`)** | `D5` (`GPIO14`) | `D5` → F–M riser → Top `W3` socket → `M–M` loop → Top `GND` socket → F–M riser → `GND` |
| **Wire 4 (`W4`)** | `D6` (`GPIO12`) | `D6` → F–M riser → Top `W4` socket → `M–M` loop → Top `GND` socket → F–M riser → `GND` |
| **`START` Push-Button** | `D7` (`GPIO13`) | `D7` ↔ Push-Button ↔ `GND` (`INPUT_PULLUP`) |
| **TM1637 Timer Display** | `D3` (`GPIO0`), `RX` (`GPIO3`) | `CLK` → `D3`, `DIO` → `RX`, `VCC` → `3V3`, `GND` → `GND` |
| **Passive Buzzer** | `D8` (`GPIO15`) | `(+)` on `D8`, `(-)` to `GND` rail (seated on breadboard under lid vents) |
| **Red `ACTIVE` LED** | `D0` (`GPIO16`) | `D0` → `220 Ω` → LED `(+)` → `GND` rail (on breadboard behind front hole) |
| **Green `DEACTIVATED` LED** | `D4` (`GPIO2`) | Adjacent `3V3` → `220 Ω` → LED `(+)` → `D4` (Active `LOW`, boot-safe) |
| **5V Power + Cutoff** | `VIN` / `GND` | `5V Adapter (+)` → Rear `ON/OFF` Switch → `VIN`; `5V Adapter (-)` → `GND` |

### Jumper Wire Summary (Minimized)
- **14× Female-to-Male (`F–M`):** `8×` for `W1–W4` and `GND` lid sockets *(or `5×` if the 4 top `GND` sockets share 1 riser)*, `4×` for the TM1637 timer display (`VCC`, `GND`, `CLK`, `DIO`), `2×` for the panel `START` button (`D7` and `GND`).
- **6× Male-to-Male (`M–M`):** `4×` colored loops on top (`W1–W4`), `2×` internal `GND` rail hops (`NodeMCU GND` & `Buzzer (-)`). *(Mounting the buzzer and LEDs straight onto the internal breadboard behind case holes saves 6 F–M wires.)*

---

## Uploading & Board Notes

1. **Always turn the rear `ON/OFF` switch OFF** (and disconnect `5V` from `VIN`) before plugging the NodeMCU into a computer via USB.
2. Open `bomb_defuser_nodemcu/bomb_defuser_nodemcu.ino` in Arduino IDE, select **NodeMCU 1.0 (ESP-12E Module)**, upload, and monitor at **`115200` baud**.
3. **ESP-only board notes:** Works directly on **NodeMCU ESP8266**, **Wemos D1 Mini (ESP8266)**, or **ESP32 DevKit** variants. Keep `D3 (GPIO0)` unused and never wire a grounded pull-wire to `D4 (GPIO2)` or the ESP8266 won't boot. **ESP-01** only exposes 2–4 GPIOs and cannot drive this 8-pin build directly without an I/O expander (`PCF8574`).
