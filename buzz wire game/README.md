# Timed Buzz Wire Game (NodeMCU ESP8266)

An ESP8266 port of the timed Buzz Wire skill game ([reference video](https://www.youtube.com/watch?v=MsHMBPJExv0)) with **Lift-to-Start** timing (timer stays at `00.00s` while resting on `START` and begins the instant you lift the wand), **passive buzzer feedback**, and **EEPROM Top-3 High Scores**. Available in **two builds**:

1. **Breadboard (`MAX7219` + 3 Green Life LEDs):** [`buzz_wire_nodemcu/buzz_wire_nodemcu.ino`](buzz_wire_nodemcu/buzz_wire_nodemcu.ino) · [`connections.txt`](connections.txt) · [`components_required.txt`](components_required.txt) · [`buzz_wire_circuit.png`](buzz_wire_circuit.png)
2. **1.8" ST7735 TFT + Blip Hearts (Zero PCB & Breadboard):** [`buzz_wire_tft_nodemcu/buzz_wire_tft_nodemcu.ino`](buzz_wire_tft_nodemcu/buzz_wire_tft_nodemcu.ino) · [`components_required.txt`](buzz_wire_tft_nodemcu/components_required.txt) · [`zero_pcb_layout.txt`](buzz_wire_tft_nodemcu/zero_pcb_layout.txt) · [`breadboard_layout.txt`](buzz_wire_tft_nodemcu/breadboard_layout.txt) · [`buzz_wire_zero_pcb_circuit.png`](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png) · [`buzz_wire_tft_breadboard_circuit.png`](buzz_wire_tft_nodemcu/buzz_wire_tft_breadboard_circuit.png)

## How It Works
1. Rest the grounded wand ring on the **START** pad (`D1`) to arm (`00.00s`, all `3` lives full).
2. **Lift the wand off START** to begin the timer immediately.
3. Avoid touching the copper track (`D2`)—you get `3` lives:
   - **MAX7219 Breadboard Build:** `3` **Green LEDs** start **ON** (`D3, D4, RX`); each touch turns **1 Green LED OFF**.
   - **1.8" TFT Zero PCB Build:** `3` pixel-art **Hearts** appear on screen (no external LEDs needed!); each touch makes 1 heart vanish in an **Avengers: Infinity War Blip dust animation**.
4. Reach **STOP** (`D5` on MAX7219 / `D6` on TFT) before `0` lives to lock your `SS.cc` time and save Top-3 records to `EEPROM`.

## Diagrams
![Buzz Wire MAX7219 Circuit](buzz_wire_circuit.png)
![Buzz Wire 1.8 TFT Zero PCB Circuit](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png)

## Hardware & Flashing Safety
- **MAX7219 Build:** Put a **1N4007** diode between `VIN` (`5V`) and MAX7219 `VCC` (`~4.3V`); switch 5V **OFF** and unplug `RX (LED 3)` + `VIN` before USB upload.
- **1.8" TFT Zero PCB Build:** Runs natively on **`3.3V`** (`LED` backlight through `220 Ω` to `3V3`), uses `D4` for hardware `TFT_CS`, leaves **`RX (GPIO3)` free**, and requires **Adafruit GFX Library** + **Adafruit ST7735 and ST7789 Library**. Flip 5V **OFF** / remove `VIN` before USB upload.
