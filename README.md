# Chess Clocks (Arduino-compatible)

This site describes chess clocks created based on Arduino-compatible boards (Arduino Nano, Arduino Pro Mini, XIAO Seeed SAMD21, ESP32-C6, CH32V006).
The code is written in C++ and uses the Arduino framework. Different targets are managed via PlatformIO. 
Although these clocks are still experimental, they are fully functional and reliable. I regularly use them in club games. 
Clocks 2, 3 and 4 have been used in official blitz, rapid and classic tournaments.

These clocks are still too expensive to build for sale since I spend a long time creating the case and soldering. 
I am currently testing different microcontrollers, display drivers, and lever mechanisms.
A viable product will require a custom-made PCB and a 3D printed case. This is a goal for the next versions, which 
should make the clocks cheaper, more robust, and easier to assemble. Then I could sell them.

## Current models

First model (Clock 1) using 3xAA batteries, TM1637 displays, and led-powered arcade buttons 
in a resin-coated wooden case. It ran on an Arduino Nano. Most of the code evolved in this model,
but I no longer update it.
![Chess Clock 1](images/chess-clock_1.png)

Second model (Clock 2) using 3xAA batteries, HT16K33 displays and pull-up resistors. Microswitches are
used for the lever, with magnets at the tips to attract the lever and not need a spring. It also runs on an Arduino Nano.
![Chess Clock 2](images/chess-clock_2.png)

The third model (Clock 3) uses a Li-ion battery with a TP4056 charger module. It is lighter and smaller than 
the previous models and runs on an 8MHz Arduino Pro Mini.
![Chess Clock 3](images/chess-clock_3.png)

I also built Clock 3 with a transparent Acrilic case.
![Chess Clock 3 - transparent](images/chess-clock_3y.png)

Clock 4 uses a single ESP32-C6 microcontroller and does not need a separate charger module, nor an RTC. It is the most efficient
one so far. It also uses a pair of reed switches to detect the lever position. Clock 5 uses a XIAO Seeed SAMD21 microcontroller 
and a pair of reed switches to detect the lever position. From the outside, the clocks look the same.

![Chess Clock 4 / 5](images/chess-clock_5.png)

I am designing a 3D-printed case for Clock 5. After this, I might create a prototype with the CH32V006 and then
the next versions will use a custom PCB.

## Features

All have 22 presets for different time controls, including increment. Long pause allows adding or removing time during
a game. Sleep mode for power saving (after 5 minutes of inactivity). Different build targets adjust the code for each
platform adding necessary components if necessary (e.g. DS3231 RTC module for drift correction of the Arduino's millis() 
timer which uses a ceramic resonator instead of a crystal.)

The cases are currently CNC-cut from 2mm basswood (Clock 3 was also cut from transparent 2mm acrylic). The seesaw switch 
is mounted on the top of the case and uses magnets to attract the switch to the left or right side. In Clocks 2 and 3, 
two microswitches are mounted under the seesaw switch to detect which side is pressed. Any slight movement of the 
seesaw switch will trigger a button press. Clocks 4 and 5 use reed switches, are less noisy and lighter.

The case for Clock 3 was decorated with 0.5 mm wood sheets.

The current code in this repository, and list of material plus schematic/protoboard is for Clocks 2 to 5 (selected via 
Platform IO as targets cmx3, cmx4, and cmx5). I no longer update the code for Clock 1.

## Hardware

Materials used for this project:
- 1 ESP32-C6 (CMX-4), XIAO Seeed SAMD21 (CMX-5), Arduino Pro Mini 3V3 8MHz (CMX-3) or Arduino Nano 5V 16MHz (CMX-2).
- 2x Adafruit-compatible HT16K33 4-digit 7-segment LED displays (I2C)
- 1 passive 5V buzzer
- 2 player buttons (2 microswitches or 2 reed switches - for the lever)
- 3 control push buttons (start/pause/reset)
- 6 resistors (2x 1k, 2x 10k, 390k/220k, 100k/220k depending on the target)
- Power supply (Clock 3/4/5: 3,7V Li-ion battery or Clock 2: 3x AA batteries)
- 3 100µF capacitors (to filter noise)
- 4 100nF or 220nF capacitors (to filter noise)
- 1 1N5817 Schottky diode for reverse polarity protection
- 1 1N4148 diode for buzzer protection
- 2 BC548 transistors (for Li-ion battery circuit in clocks 3 and 5, and buzzer)
- 1 IRLZ44N MOSFET (Clock 3 and 5: for Li-ion battery circuit)
- 1 TP4056 Li-ion battery charger module (Clocks 3 and 5: for Li-ion battery circuit)
- 1 DS3231 RTC module (in Arduino targets - clocks 2 and 3, for accurate timekeeping)
- 1 Enclosure case and seesaw lever with magnets (CNC cut)
- 1 On/off switch

Schematic for Clock 5 (SAMD21):
![Schematic](images/cmx5-schematic.png)

## Case design

Currently, I cut and assemble the cases using sheets of wood or acrylic. The case is designed to be CNC-cut from 2mm sheets.
These are the DXF files for Clock 3.

The DXF files for CNC cutter (Clock 3):
- [2mm Basswood - 1.8mm slots](dxf/2mm-basswood.dxf)
- [2mm Acrylic - 2mm slots](dxf/2mm-acrylic.dxf)

CNC cutting layout screenshot for Clock 3 (this is what the file above looks like in Lightburn):
  ![CNC Layout - screenshot](images/LB_screenshot.png)

Circuit in the case (Clock 2 - old model). Programming is possible via the USB port of the Arduino Nano. 
The case is closed by pressing the halves together. Repairing is harder than Clock 3 and there are too
many wires.
![Clock 2](images/open_clock_2.jpeg)

Prototyping Clock 3. It uses a seesaw mechanism with 2 microswitches and magnets. The magnets are not used for
switching, but to attract the seesaw switch to the left or right side. 
Any slight movement of the seesaw switch will trigger a button press.
![Clock 3](images/proto_3.jpeg)

Circuit in the (new) case during programming (Clock 3). Four rubber feet glued to screws are used to place
the lower cover. It still takes a long time to assemble, but it is easier to repair than the old model.
Programming requires an FTDI adapter, since it uses a Pro Mini. There are still too many wires.
![Clock 2](images/open_clock_3.jpeg)

Circuit in Clock 5 (SAMD21). Not as many wires as in previous models: I used an universal PCB to solder most
of the components.
![Clock 5](images/open_clock_5.jpeg)

Clocks 4 and 5 use a pair of reed switches to detect the lever position. The lever holds 6mmx2mm magnets that turn
on the reed switches when the lever is pressed. The reed switches are cheaper and more efficient than the microswitches.
![Clock 5 - reed switches](images/lever_reed_switches.jpeg)

## Software

The code is written in C++ and uses the Arduino framework. Compile the `Chess_Clock_2` folder and upload to 
the correct Arduino / ESP board. Use PlatformIO to select the target (cmx2, cmx3, cmx4, or cmx5) and 
upload the code to the board (e.g. `pio run -e cmx5 -t upload`).

## Project files

Files are in the `Chess_Clock_2` folder. They are used for both clocks, but the `config.h` file must be modified 
for the correct hardware configuration (battery, display, pins):

- `Chess_Clock_2.ino` - main sketch
- `config.h` - per-unit hardware configuration (battery, display, pins)
- `battery.h / battery.cpp` - battery voltage reading and low-battery warnings
- `notes.h, sound.h / sound.cpp` - buzzer tones and game-over melody
- `display.h / display.cpp` - 7-segment display rendering
- `power.h / power.cpp` - sleep mode for power saving
- `game.h / game.cpp` - game state machine: what each button does in each state
- `buttons.h / buttons.cpp` - button and lever events (pressed, released, held)
- `presets.h / presets.cpp` - time controls: factory presets and the custom one
- `preset_editor.h / preset_editor.cpp` - digit-by-digit editor for the custom preset
- `timekeeper.h / timekeeper.cpp` - the players' times, turns, bonus and move count
- `rtc.h / rtc.cpp` - optional DS3231: corrects millis() drift, no config needed
- `i2c_guard.h / i2c_guard.cpp` - avoids a bug that freezes the clock at startup

## User Guide
### Selecting the game duration
When powered on, the clock starts in game duration mode. To confirm the current duration, press ⏸️ / ▶️. 
This will put the clock into paused mode. Press ⏸️ / ▶️ again to start the countdown on the active display 
(the side of the raised lever).

To select a different duration, use ➕ to move forward or ➖ to go back. There are 22 preset game time options. 
The first display shows the option number and the second display shows the time in minutes + bonus in seconds:

- Bullet (00-03): 1+0, 1+1, 2+0, 2+1
- Blitz (04-07): 3+0, 3+2, 5+0, 5+3
- Rapid (08-15): 10+0, 10+5, 15+0, 15+10, 25+0, 25+10, 30+0, 30+15
- Classic (16-21): 45+0, 45+30, 60+0, 60+30, 90+0, 90+30

The clock remembers the last option selected, even after being turned off.

Press pause for 2+ seconds in this mode to save a custom preset (option 22) with a user-defined time and bonus.

### To get started

Turn on the clock (power button). The displays show the last game duration used.

Position the lever so the starting player can press it when the game begins, and press ⏸️ / ▶️ to start the 
countdown with the current duration.

The clock enters game mode.

Each press of the lever adds a bonus in seconds (if the selected duration has a bonus set) before stopping 
the corresponding clock.

### Time adjustment
To adjust time during a game (to apply penalties):

1. Pause the game with ⏸️ / ▶️. The clock enters paused mode.
2. Press and hold ⏸️ / ▶️ for 2 seconds. The clock enters time adjustment mode. Only the first display will be lit.
3. If the first display's time is not to be changed, press ⏸️ / ▶️ to skip to the second display.
4. Adjust the time on the active display using the ➕ (adds 1 minute) and ➖ (removes 1 minute) buttons. To confirm, press ⏸️ / ▶️.
5. Pressing ⏸️ / ▶️ while the first display is lit selects the second display (turns off the first, turns on the second). Pressing this key again returns to paused mode.
6. To exit paused mode, press ⏸️ / ▶️ again to restart the countdown.

The clock displays time in MM:SS format up to 99:59. Larger values are shown in H:MM format (e.g., 1:40), 
with the ":" of the active clock blinking every half-second. The clock returns to MM:SS format once the H:MM 
countdown drops below 1:38. The maximum supported time is 9:59:59.

### End of game
When a player's time reaches zero, game mode ends:

1. The clocks stop counting (finished mode)
2. A tune is played

To start a new game after time has run out, press ⏸️ / ▶️.

### Restart
To restart at any time, turn the clock off and back on (power button) or, while paused or finished, press the ➕ and ➖ buttons simultaneously. The clock restarts (in game duration mode) with the last duration used.

### Operation and power
On startup, if the batteries need to be replaced, the displays will flash the message BAtt Lo-- twice along with three soft beeps, before displaying the game duration. The sounds will repeat every minute while the clock is on.

The clock will enter low-power mode and turn off the displays if it is not in game mode (counting time) and remains untouched — with no button or lever pressed — for more than 5 minutes. Pressing any button or lever will wake the clock.

In low-power mode, consumption is very low but not zero. After using the clock, turn it off.

To charge the battery, connect a USB-A to USB-C cable to the back of the clock. When charging is complete, the indicator LED will turn blue. USB-C to USB-C cables do not work on older clocks.

### Other features
- Turn sound off pressing the ➖ button for 3 seconds, or turn sounds on pressing ➕ for 3 seconds, when paused.
  Turning off sound does not turn off the Low Battery beep at startup.
- View how many moves were played and total time by pressing ➖ when paused. 
- A user-defined timeset/bonus preset can be added by long pausing in the initial preset screen. It will be added
at position 22. You can adjust 0-9 hours, 0-59 minutes, and 0-59 bonus seconds by adding / subtracting to individual digits.
A new user-defined preset overrides it.