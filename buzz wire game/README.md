# Timed Buzz Wire Game (NodeMCU ESP8266 + 1.8" TFT)

The TFT build runs a three-minute countdown, shows three pixel-art hearts, and keeps a Top-3 leaderboard. Each wire touch blips one heart; the third touch ends the game. A three-pin buzzer module plays event tones.

## Project files
- Game sketch: [`buzz_wire_tft_nodemcu.ino`](buzz_wire_tft_nodemcu/buzz_wire_tft_nodemcu.ino)
- Parts list: [`components_required.txt`](buzz_wire_tft_nodemcu/components_required.txt)
- Breadboard wiring: [`breadboard_layout.txt`](buzz_wire_tft_nodemcu/breadboard_layout.txt)
- Zero PCB wiring: [`zero_pcb_layout.txt`](buzz_wire_tft_nodemcu/zero_pcb_layout.txt)
- Jumper test sketch: [`testing/testing.ino`](buzz_wire_tft_nodemcu/testing/testing.ino)
- Jumper test wiring: [`testing_breadboard_circuit.png`](buzz_wire_tft_nodemcu/testing/testing_breadboard_circuit.png)
- Simplified Zero PCB wiring map: [`buzz_wire_zero_pcb_circuit.png`](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png)

## How to play
1. Touch endpoint **A** (`D1`) with the grounded wand, then lift to start the three-minute timer.
2. Avoid the track (`D2`). Each touch removes one heart; the third touch ends the run.
3. Reach endpoint **B** (`D6`) to pause the timer and save the lap time.
4. Release the wand, then touch the same endpoint again (`B→B`) to reset to `03:00` and arm the reverse lap. Lifting from B starts the timer toward A. After timeout or a third hit, use the endpoint shown by `RESET AT A/B` to reset.
5. When the lap stops at A, repeat with `A→A` to reset and arm the next lap toward B. The endpoints alternate this way. In the jumper test, touch the same endpoint input to GND again to reset; lifting it starts the reverse lap.

## Buzzer cues
- Arm: 1000 Hz for 80 ms.
- Start after lifting A or B: 1500 Hz for 120 ms.
- First and second wire hits: 500 Hz for 180 ms.
- Third hit / game over: 300 Hz for 600 ms.
- Timeout: 300 Hz for 600 ms; stopped-timer reset: 880 Hz for 80 ms.
- Win: four ascending notes at 523, 659, 784, and 1047 Hz.

Both sketches also sound countdown warnings: two 880 Hz, 60 ms beeps at 2 minutes; two 660 Hz, 120 ms beeps at 1 minute; and three 440 Hz, 70 ms beeps at 30 seconds.

The test sketch plays one 1500 Hz, 120 ms beep on startup.

## Hardware notes
- Use the **3-pin buzzer module**. Connect its signal/input to NodeMCU `D8` (`GPIO15`) in the game build or `D0` (`GPIO16`) in the jumper test; connect `VCC` to the module-rated supply and `GND` to common ground.
- The TFT uses 3.3 V logic. Add a 220–330 Ω LED backlight resistor only if the display board lacks one; connect RST to 3V3 because the sketch performs a software reset. Install the Adafruit GFX and Adafruit ST7735/ST7789 libraries.
- If using a screw terminal for the course, use a 3-pin terminal for A, track, and B. Connect the wand loop directly to common GND.
- In both builds, A is `D1` (`GPIO5`) and B is `D6` (`GPIO12`). The jumper test buzzer uses `D0` (`GPIO16`); unplug the `RX` track lead while uploading over USB.
- Switch off the 5 V supply and disconnect `VIN` before USB upload.

## Circuit diagrams
![TFT breadboard circuit](buzz_wire_tft_nodemcu/buzz_wire_tft_breadboard_circuit.png)

![TFT Zero PCB circuit](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png)
