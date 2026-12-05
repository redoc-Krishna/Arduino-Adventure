# Timed Buzz Wire Game (NodeMCU ESP8266 + 1.8" TFT)

The TFT build runs a three-minute countdown, shows three pixel-art hearts, and keeps a Top-3 leaderboard. Each wire touch blips one heart; the third touch ends the game. A passive piezo buzzer plays distinct pitches for each event.

## Project files
- Game sketch: [`buzz_wire_tft_nodemcu.ino`](buzz_wire_tft_nodemcu/buzz_wire_tft_nodemcu.ino)
- Parts list: [`components_required.txt`](buzz_wire_tft_nodemcu/components_required.txt)
- Breadboard wiring: [`breadboard_layout.txt`](buzz_wire_tft_nodemcu/breadboard_layout.txt)
- Zero PCB wiring: [`zero_pcb_layout.txt`](buzz_wire_tft_nodemcu/zero_pcb_layout.txt)
- Jumper test sketch: [`testing/testing.ino`](buzz_wire_tft_nodemcu/testing/testing.ino)
- Jumper test wiring: [`testing_breadboard_circuit.png`](buzz_wire_tft_nodemcu/testing/testing_breadboard_circuit.png)

## How to play
1. Rest the grounded wand on **START** (`D1`) to arm the game.
2. Lift the wand to start the timer.
3. Avoid the track (`D2`). Each touch removes one heart; the third touch ends the game.
4. Reach **STOP** (`D6`) before time or lives run out to win and save your elapsed time in the Top-3 EEPROM leaderboard.
5. After a win, timeout, or game over, release the wand and touch **STOP** again to reset the display to `03:00.00`. In the jumper test, disconnect and reconnect **STOP** to GND. The reset leaves the timer stopped; use **START** to arm, then lift the wand to begin.

## Buzzer cues
- Blocked start while STOP is connected: 300 Hz for 150 ms.
- Arm: 1000 Hz for 80 ms.
- Start: 1500 Hz for 120 ms.
- First and second wire hits: 500 Hz for 180 ms.
- Third hit / game over: 300 Hz for 600 ms.
- Timeout: 300 Hz for 600 ms; stopped-timer reset: 880 Hz for 80 ms.
- Win: four ascending notes at 523, 659, 784, and 1047 Hz.

Both sketches also sound countdown warnings: two 880 Hz, 60 ms beeps at 2 minutes; two 660 Hz, 120 ms beeps at 1 minute; and three 440 Hz, 70 ms beeps at 30 seconds.

The test sketch plays one 1500 Hz, 120 ms beep on startup.

## Hardware notes
- Use a **2-pin passive piezo buzzer**. Connect `+` to NodeMCU `D8` (`GPIO15`) and `-` to `GND`; an active buzzer cannot reproduce the different pitches.
- The TFT uses 3.3 V logic and a 220–330 Ω resistor on its LED backlight. Install the Adafruit GFX and Adafruit ST7735/ST7789 libraries.
- For the jumper test, keep `D3` (`GPIO0`) high during reset and unplug the `RX`/`TX` test leads while uploading over USB.
- Switch off the 5 V supply and disconnect `VIN` before USB upload.

## Circuit diagrams
![TFT breadboard circuit](buzz_wire_tft_nodemcu/buzz_wire_tft_breadboard_circuit.png)

![TFT Zero PCB circuit](buzz_wire_tft_nodemcu/buzz_wire_zero_pcb_circuit.png)
