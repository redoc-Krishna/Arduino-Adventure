# Timed Buzz Wire Game (NodeMCU ESP8266 + 1.8" TFT)

A 3-minute countdown Buzz Wire skill game with **5 pixel-art hearts** (Infinity War Blip dust dispersion on hit), **alternating A/B lap endpoints**, **MH-FMD 3-pin active-LOW buzzer cues**, and a **RAM-only Top-3 leaderboard** (tracks fastest times and clears automatically on power-off).

## Project Files
- Sketch: [`buzz_wire_nodemcu.ino`](buzz_wire_nodemcu/buzz_wire_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Breadboard Wiring & Diagram: [`breadboard_layout.txt`](breadboard_layout.txt) · [`buzz_wire_tft_breadboard_circuit.png`](buzz_wire_tft_breadboard_circuit.png)
- Zero PCB Wiring & Diagram: [`zero_pcb_layout.txt`](zero_pcb_layout.txt) · [`buzz_wire_zero_pcb_circuit.png`](buzz_wire_zero_pcb_circuit.png)

## How to Play
1. Touch either endpoint **A** (`D1`) or **B** (`D6`) with the grounded wand, then **lift** to start the `03:00.00` countdown toward the opposite endpoint.
2. Guide the wand along the copper track (`D2`). Brief touches blip 1 heart (`100 ms` beep); continuous contact drains 1 heart every `500 ms` with continuous beeping. The 5th hit ends the run.
3. Touching the starting pad again after the first `3 s` resets the run and arms it until the ring is lifted.
4. Reach the opposite endpoint to freeze your lap time and update the vertical Top-3 `BEST:` list (RAM-only, clears on power-off).
5. When stopped, failed, or won, touch **either A or B** (after lifting) to reset to `03:00.00` and arm the next lap.

## Buzzer Cues (MH-FMD 3-Pin Active-LOW on `D4`)
- **Arm:** `80 ms` | **Start:** `120 ms` | **Wire Hit:** `100 ms` min (continuous while held, 1 heart / `500 ms`) | **Game Over / Timeout:** `600 ms`
- **Countdown Warnings (visual only):** `2:00`, `1:30`, `1:00`, `0:30`
- **Win:** `90 ms` × 4 celebratory pulses

## Hardware & Flashing Notes
- **`B` Pad on `D6 (GPIO12)`:** Reclaimed safely after `tft.initR()` so `RX`/`TX` remain free for USB serial and pads never interfere with flashing or USB power.
- **Buzzer on `D4 (GPIO2)` & `TFT CS` on `D3 (GPIO0)`:** Keeps the buzzer silent during USB uploads and flashes the onboard NodeMCU LED in sync with each beep.
- **Power (No External 5V Adapter):** Power the NodeMCU directly over **Micro-USB** (USB port or power bank); the TFT and buzzer draw `3V3`/`GND` from the NodeMCU.
- **Power-Bank Keep-Alive:** Core `3.x` turns Wi-Fi off at boot, dropping total draw below power-bank auto-shutoff thresholds. The sketch keeps a hidden, zero-client, non-persistent AP awake (`WIFI_NONE_SLEEP`, `20.5 dBm`, `100 ms` beacons) so power banks stay on with zero wiring changes.
- **TFT (`3.3V` logic):** `CS → D3`, `AO/A0 (DC) → D0`, `RST → RST`, `SDA → D7`, `SCK → D5`, `VCC → 3V3`, `LED → 220/330 Ω → 3V3` (skip external resistor only if your TFT module already has an onboard backlight resistor). Install **Adafruit GFX Library** + **Adafruit ST7735 and ST7789 Library**.

## Circuit Diagrams
![TFT Breadboard Circuit](buzz_wire_tft_breadboard_circuit.png)
![TFT Zero PCB Circuit](buzz_wire_zero_pcb_circuit.png)
