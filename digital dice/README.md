# Digital Dice (NodeMCU ESP8266 — 1-in-10 Lucky Six)

A push-button digital dice on **NodeMCU ESP8266** with a **Common-Cathode 7-segment display (`5161AS`)**, **`ROLL` button (`D3`)**, and 5V adapter power. A Fisher-Yates shuffled 10-roll bag guarantees **`6` appears once every 10 rolls** at a random turn. Available in both **Breadboard** and **Zero PCB** builds.

![Digital Dice Prototype](digital_dice_concept.jpg)

## How It Works
1. Power ON—display shows `-`.
2. Press **`ROLL`** (`D3`): cycles faces (`1–6`), draws from `rollBag[10]` (one `6` + nine random `1–5`), and blinks twice if `6` lands.
3. Set `#define USE_EXACT_10_CYCLE false` for independent `10%` per-roll odds.

## Project Files
- Sketch: [`digital_dice_nodemcu/digital_dice_nodemcu.ino`](digital_dice_nodemcu/digital_dice_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Breadboard Wiring & Diagram: [`connections.txt`](connections.txt) · [`digital_dice_circuit.png`](digital_dice_circuit.png)
- Zero PCB Layout & Diagram: [`zero_pcb_layout.txt`](zero_pcb_layout.txt) · [`digital_dice_zero_pcb_circuit.png`](digital_dice_zero_pcb_circuit.png)

## Pinout Summary
![Digital Dice Circuit Diagram](digital_dice_circuit.png)

| Component | NodeMCU Pin | Connection |
| :--- | :--- | :--- |
| **Segments `a–g`** | `D1, D2, D5, D6, D7, D0, D8` | Each via `220 Ω` → `5161AS` segment (`GPIO5, 4, 14, 12, 13, 16, 15`) |
| **Display `COM`** | `GND` | `5161AS` Common-Cathode pin `3` or `8` → `GND` |
| **`ROLL` Button** | `D3` (`GPIO0`) | `D3` ↔ Button ↔ `GND` (`INPUT_PULLUP`; release on boot) |
| **5V Power** | `VIN` / `GND` | `5V (+)` → Rear `ON/OFF` Switch → `VIN`; `5V (-)` → `GND` |

## Zero PCB Build
![Digital Dice Zero PCB Diagram](digital_dice_zero_pcb_circuit.png)

## Uploading & Board Compatibility
- Turn the 5V switch **OFF** (disconnect `VIN`) and release the `D3` button before plugging USB (`115200` baud).
- Built specifically for **ESP8266** (`NodeMCU 1.0 (ESP-12E)` or `Wemos D1 Mini` matching `GPIO5/4/14/12/13/16/15/0`). **ESP32** DevKit boards require GPIO remapping (`GPIO12`/`16`/`A0` differ), and **ESP-01** needs an I/O expander (`PCF8574`/`74HC595`).
