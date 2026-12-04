# Digital Dice (NodeMCU ESP8266 — 1-in-10 Lucky Six)

A push-button digital dice built on **NodeMCU ESP8266** inside a **compact slim enclosure** (half-size 400-point breadboard) with a **1-digit Common-Cathode 7-segment display (`5161AS`)**, a **`ROLL` push-button**, and direct 5V adapter power. Unlike standard `1/6` odds, a shuffled 10-roll bag guarantees **`6` appears once in every 10 rolls** at an unpredictable turn.

![Digital Dice Prototype](digital_dice_concept.jpg)

---

## How It Works

1. Flip the **rear ON/OFF switch** ON—the 7-segment display shows `-` until the first roll.
2. Press the **`ROLL`** push-button (`D3`):
   - The display cycles rapidly through animated faces (`1–6`).
   - It pulls the next outcome from a Fisher-Yates shuffled 10-roll array (`rollBag[10]` containing **one `6`** and **nine random numbers `1–5`**).
3. The final result appears on the 7-segment display—when **`6`** lands, the `6` briefly blinks twice before holding steady; values **`1–5`** stay steady immediately.
4. *(Optional)* Set `#define USE_EXACT_10_CYCLE false` in the sketch to switch from the guaranteed 10-roll cycle to independent `10%` probability per roll.

```mermaid
flowchart TD
    A[Rear Switch ON - Display '-'] --> B{ROLL Button D3 Pressed?}
    B -- Yes --> C[Take Next Slot from 10-Roll Shuffled Bag<br/>1x '6' + 9x Random '1-5']
    C --> D[Cycle Animated Faces 1-6]
    D --> E{Result == 6?}
    E -- Yes --> F[Blink '6' Twice & Hold on 5161AS Display]
    E -- No --> G[Show Digit 1-5 on 5161AS Display]
    F --> B
    G --> B
```

---

## Project Files

- Sketch: [`digital_dice_nodemcu/digital_dice_nodemcu.ino`](digital_dice_nodemcu/digital_dice_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Wiring Guide: [`connections.txt`](connections.txt)
- Prototype Image: [`digital_dice_concept.jpg`](digital_dice_concept.jpg)
- Circuit Diagram: [`digital_dice_circuit.png`](digital_dice_circuit.png)

---

## Pinout & Connections

![Digital Dice Circuit Diagram](digital_dice_circuit.png)

| Component | NodeMCU Pin | Connection Details |
| :--- | :--- | :--- |
| **Segment `a`** | `D1` (`GPIO5`) | `D1` → `220 Ω` → Display pin `a` |
| **Segment `b`** | `D2` (`GPIO4`) | `D2` → `220 Ω` → Display pin `b` |
| **Segment `c`** | `D5` (`GPIO14`) | `D5` → `220 Ω` → Display pin `c` |
| **Segment `d`** | `D6` (`GPIO12`) | `D6` → `220 Ω` → Display pin `d` |
| **Segment `e`** | `D7` (`GPIO13`) | `D7` → `220 Ω` → Display pin `e` |
| **Segment `f`** | `D0` (`GPIO16`) | `D0` → `220 Ω` → Display pin `f` |
| **Segment `g`** | `D8` (`GPIO15`) | `D8` → `220 Ω` → Display pin `g` |
| **Display `COM`** | `GND` | Common-Cathode (`5161AS`) middle pins → `GND` |
| **`ROLL` Button** | `D3` (`GPIO0`) | `D3` ↔ Push-Button ↔ `GND` (`INPUT_PULLUP`; release on boot) |
| **5V Power + Cutoff** | `VIN` / `GND` | `5V Adapter (+)` → Rear `ON/OFF` Switch → `VIN`; `5V Adapter (-)` → `GND` |

### Jumper Wire & Build Summary
- **10× Female-to-Male (`F–M`):** `8×` for panel-mounted 7-segment display (`a–g` + `COM` to `GND`), `2×` for `ROLL` push-button (`D3` and `GND`).
- **4× Male-to-Male (`M–M`):** internal breadboard routing (`GND` rail, `VIN` distribution, and pin hops).
- **Compact Layout:** uses `7× 220 Ω` segment resistors on a half-size (400-point) breadboard inside a compact slim enclosure.

---

## Uploading & Board Notes

1. **Always turn the rear `ON/OFF` switch OFF** (and disconnect `5V` from `VIN`), and do **not** hold down the `ROLL` button on `D3` when powering on or flashing via USB.
2. Open `digital_dice_nodemcu/digital_dice_nodemcu.ino` in Arduino IDE, select **NodeMCU 1.0 (ESP-12E Module)**, upload, and view roll cycle stats in the Serial Monitor at **`115200` baud**.
3. **ESP-only board notes:** Use a **Common-Cathode (`5161AS`)** display so `D8` stays `LOW` at startup. Works on **NodeMCU ESP8266**, **Wemos D1 Mini (ESP8266)**, or **ESP32 DevKit**. **ESP-01** only exposes 2–4 GPIOs and cannot drive this 8-GPIO display + button build directly without an expander (`PCF8574` or `74HC595`).
