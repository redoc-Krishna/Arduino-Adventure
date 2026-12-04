# Bomb Diffuser Game (NodeMCU ESP8266)

A 4-wire, 1-minute countdown bomb-defusal prop built around a **NodeMCU ESP8266**, featuring top-ejectable jumper wire bridges (`W1–W4`), a **TM1637 4-digit timer**, passive-buzzer sound cues, Red/Green status LEDs, and 5V adapter power. Available in both **Breadboard** and **Zero PCB** builds.

![Bomb Diffuser Prototype](bomb_diffuser_concept.jpg)

## How It Works
1. Power ON with all four `M–M` wire loops (`W1–W4`) plugged in and press **`START`** (`D7`) to randomize `safeWire` (`0–3`), light the **Red** LED, and start the **60s countdown**.
2. Passive buzzer ticks every `1s` (`1900 Hz`), speeding up at `≤15s` (`0.5s`, `2200 Hz`) and `≤5s` (`0.25s`, `2500 Hz`).
3. **Safe wire pulled:** Victory chime + **Green** LED. **Wrong wire or `00:00`:** Siren + flashing **Red** LED.

## Project Files
- Sketch: [`bomb_defuser_nodemcu/bomb_defuser_nodemcu.ino`](bomb_defuser_nodemcu/bomb_defuser_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Breadboard Wiring & Diagram: [`connections.txt`](connections.txt) · [`bomb_diffuser_circuit.png`](bomb_diffuser_circuit.png)
- Zero PCB Layout & Diagram: [`zero_pcb_layout.txt`](zero_pcb_layout.txt) · [`bomb_diffuser_zero_pcb_circuit.png`](bomb_diffuser_zero_pcb_circuit.png)

## Pinout Summary
![Bomb Diffuser Circuit Diagram](bomb_diffuser_circuit.png)

| Component | NodeMCU Pin | Connection Details |
| :--- | :--- | :--- |
| **Wires `W1–W4`** | `D1, D2, D5, D6` | `GPIO5, 4, 14, 12` → top `M–M` loops → shared top `GND` riser → `GND` (`17` jumpers total) |
| **`START` Button** | `D7` (`GPIO13`) | `D7` ↔ Button ↔ `GND` (`INPUT_PULLUP`) |
| **TM1637 Timer** | `D3` (`GPIO0`), `RX` (`GPIO3`) | `CLK` → `D3`, `DIO` → `RX`, `VCC` → `3V3`, `GND` → `GND` |
| **Passive Buzzer** | `D8` (`GPIO15`) | `(+)` → `D8`, `(-)` → `GND` |
| **Red / Green LEDs** | `D0` (`16`) / `D4` (`2`) | Red: `D0 → 220 Ω → LED(+) → LED(-) → GND` \| Green: `3V3 → 220 Ω → LED(+) → LED(-) → D4` |
| **5V Power** | `VIN` / `GND` | `5V (+)` → Rear `ON/OFF` Switch → `VIN`; `5V (-)` → `GND` |

## Zero PCB Build
![Bomb Diffuser Zero PCB Diagram](bomb_diffuser_zero_pcb_circuit.png)

## Uploading & Safety
- **Before USB upload:** Turn the 5V switch **OFF**, disconnect `VIN`, and **unplug `TM1637 DIO` from `RX (GPIO3)`**.
- Board in Arduino IDE: **NodeMCU 1.0 (ESP-12E Module)** (`115200` baud; `SERIAL_TX_ONLY` frees `RX`, so ESP32/ESP-01 require pin/code changes).
