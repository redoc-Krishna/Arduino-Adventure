# Timed Buzz Wire Game (NodeMCU ESP8266)

An ESP8266 port of the timed Buzz Wire skill game ([reference video](https://www.youtube.com/watch?v=MsHMBPJExv0)), featuring a live **MAX7219 8-digit timer**, **3-strike Red LEDs** (max 2 touches allowed; 3rd touch = Game Over), **passive buzzer feedback**, and **Top-3 High Score storage** in `EEPROM`.

## Project Files
- Sketch: [`buzz_wire_nodemcu/buzz_wire_nodemcu.ino`](buzz_wire_nodemcu/buzz_wire_nodemcu.ino)
- Parts List: [`components_required.txt`](components_required.txt)
- Wiring Guide: [`connections.txt`](connections.txt)
- Circuit Diagram: [`buzz_wire_circuit.png`](buzz_wire_circuit.png)

## Circuit Diagram
![Buzz Wire Circuit Diagram](buzz_wire_circuit.png)

## How to Play
1. Touch the **START pad** (`D1`) with the grounded wire-loop wand to start the timer.
2. Guide the loop along the copper track (`D2`) without touching it—each touch lights up a Red Strike LED (`1` → `2` → `3` on `D3`, `D4`, `RX`). **3rd touch = Game Over.**
3. Reach the **STOP pad** (`D5`) to freeze your time (`SS.cc`) and save Top-3 fastest times in `EEPROM`.
