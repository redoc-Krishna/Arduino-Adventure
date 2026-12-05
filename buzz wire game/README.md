# Timed Buzz Wire Game (NodeMCU ESP8266)

An ESP8266 port of the timed Buzz Wire skill game ([reference video](https://www.youtube.com/watch?v=MsHMBPJExv0)), featuring a live **MAX7219 8-digit timer**, **3-strike Red LEDs** (max 2 touches allowed; 3rd touch = Game Over), **passive buzzer feedback**, and **Top-3 High Score storage** in `EEPROM`.

## Project Files
- Sketch: [`buzz_wire_nodemcu/buzz_wire_nodemcu.ino`](buzz_wire_nodemcu/buzz_wire_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Wiring Guide: [`connections.txt`](connections.txt)
- Circuit Diagram: [`buzz_wire_circuit.png`](buzz_wire_circuit.png)

## Optional TFT Build
- Game sketch: [`buzz_wire_tft_nodemcu.ino`](buzz_wire_tft_nodemcu/buzz_wire_tft_nodemcu.ino)
- Parts: [`components_required.txt`](buzz_wire_tft_nodemcu/components_required.txt)
- Build layouts: [`breadboard_layout.txt`](buzz_wire_tft_nodemcu/breadboard_layout.txt), [`zero_pcb_layout.txt`](buzz_wire_tft_nodemcu/zero_pcb_layout.txt)
- Test sketch: [`testing/testing.ino`](buzz_wire_tft_nodemcu/testing/testing.ino)
- Test wiring: [`testing_breadboard_circuit.png`](buzz_wire_tft_nodemcu/testing/testing_breadboard_circuit.png)
- Game circuits: [`breadboard`](buzz_wire_tft_nodemcu/buzz_wire_tft_breadboard_circuit.png), [`Zero PCB`](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png)

## Circuit Diagram
![Buzz Wire Circuit Diagram](buzz_wire_circuit.png)

## How to Play
1. Power the board using the **5V DC adapter** via the inline **ON/OFF switch** to `VIN`/`GND` (or via USB for testing).
2. Touch the **START pad** (`D1`) with the grounded wire-loop wand to start the timer.
3. Guide the loop along the copper track (`D2`) without touching it—each touch lights up a Red Strike LED (`1` → `2` → `3` on `D3`, `D4`, `RX`). **3rd touch = Game Over.**
4. Reach the **STOP pad** (`D5`) to freeze your time (`SS.cc`, clamped at `99.99s`) and save Top-3 fastest times in `EEPROM`. Whenever you beat a Top-3 record, the new rank and time print to the **Serial Monitor (`115200` baud)**.

## Important Hardware & Flashing Notes
- **MAX7219 Level Compatibility**: Place a **1N4007 (or 1N4148) diode** in series between NodeMCU `VIN` (`5V`) and MAX7219 `VCC` (anode to `VIN`, cathode band to `VCC`). This drops `~5V` to `~4.3V`, keeping MAX7219's `V_IH` (`~3.0V`) safely below the ESP8266's `3.3V` GPIO output.
- **USB Flashing Safety**: Always turn the 5V ON/OFF switch **OFF** and **unplug `RX` (LED 3) and `VIN`** before uploading code via USB.
