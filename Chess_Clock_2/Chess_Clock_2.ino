/* Chess Clock 2 - For Clock models CMX-2 and CMX-3
 * Version 2.1.0 (added move count and total time stats - 2026-08-19)
 * Version 2.3.0 (multi-board: Pro Mini, Nano, XIAO ESP32-C6, XIAO SAMD21; I2C freeze fix - 2026-12-07)
 * Version 2.3.1 (presets moved to their own module, no change in behavior - 2026-12-31)
 * Version 2.3.2 (turn timing moved to its own module; fixes a turn charged twice when PAUSE is released
 *                as the lever moves, and the wrong time shown on waking after a timeout - 2026-12-31)
 * Version 2.3.3 (custom preset editor moved to its own module, no change in behavior - 2026-12-31)
 * Version 2.3.4 (button and lever detection moved to its own module, no change in behavior - 2026-12-31)
 * Version 2.4.0 (new presets: 25+0 and 25+10 - 2026-12-31)
 * @author Helder da Rocha
 */

#include <Arduino.h>

#include "config.h"     // per-unit hardware configuration (battery, display, pins)
#include "battery.h"    // battery voltage reading and low-battery warnings
#include "sound.h"      // buzzer tones and game-over melody
#include "display.h"    // 7-segment display rendering
#include "power.h"      // sleep mode for power saving
#include "buttons.h"    // button and lever events: pressed, released, held
#include "game.h"       // game state machine: what each button does in each state
#include "presets.h"    // time controls: factory presets and the custom one
#include "timekeeper.h" // the players' times, turns and move count
#include "rtc.h"        // optional DS3231: corrects millis() drift, no config needed
#include "storage.h"    // persistent settings (EEPROM / flash, depending on the board)
#include "i2c_guard.h"  // I2C timeout + bus recovery, so a glitch can't freeze the clock

#include <Wire.h>                 // i2C support
#include <Adafruit_GFX.h>         // Displays
#include "Adafruit_LEDBackpack.h" // Displays

/* ================= Hardware ================= */
// Pins, display addresses, and brightness levels now live in config.h

// Displays
Adafruit_7segment d1;
Adafruit_7segment d2;

/* ================= Power saving and battery warning variables ================= */
// Battery/idle thresholds now live in config.h

unsigned long lastActivityMs = 0;   // updated on every button press
unsigned long lastRunningMs = 0;    // updated when the clock is RUNNING (for idle timeout)
bool sleeping = false;
bool justWokeUp = false;
bool awaitingButtonRelease = false;

//////////////////// FUNCTIONS ////////////////////////////

// Battery reading/warning functions live in battery.h/battery.cpp
// Sleep functions live in power.h/power.cpp
// Sound functions and the melody data live in sound.h/sound.cpp
// Display rendering functions live in display.h/display.cpp
// Button and lever detection lives in buttons.h/buttons.cpp
// The state-machine handlers live in game.h/game.cpp
// Presets (time controls) live in presets.h/presets.cpp, and the custom preset editor in preset_editor.h/preset_editor.cpp
// Player times, turns and move count live in timekeeper.h/timekeeper.cpp

//////////// ARDUINO CONTROL - setup() and loop() //////////////////

/* ================= SETUP ================= */

void setup() {
    // Persistent settings (preset, custom preset, sound). Must come before
    // soundInit() and clockInit(), which read them.
    storageBegin();

    // Control buttons and player lever
    buttonsInit();

    // Pause LED
    pinMode(LED_PAUSE, OUTPUT);
    digitalWrite(LED_PAUSE, LOW);

    // Buzzer
    pinMode(BUZZER, OUTPUT);

    #if defined(ARDUINO_ARCH_SAMD)
    // SAMD21: noTone() hangs if tone() was never called, because the
    // timer's clock is off. A 1 ms tone turns it on.
    tone(BUZZER, 1000, 1);
    #endif

    // Displays
    i2cBegin();   // frees a stuck bus, starts Wire with a timeout (instead of Wire.begin())
    d1.begin(DISPLAY_ADDRESS_1);
    d2.begin(DISPLAY_ADDRESS_2);
    d1.setBrightness(DISPLAY_ON);
    d2.setBrightness(DISPLAY_ON);

    // Warn if battery is low (on the displays only; see checkBatteryAtStartup())
    checkBatteryAtStartup(d1, d2);

    // Load saved sound on/off preference after alerting about battery, so the user can hear the warning even if sound was off last time.
    soundInit();

    // Detect an optional DS3231; falls back to plain millis() if absent
    rtcInit();

    // Load persisted preset, apply it, draw preset-selection screen
    clockInit(d1, d2);

    noTone(BUZZER);
}

/* ================= LOOP ================= */
void loop() {
    const Buttons &buttons = readButtons();

    // Any press counts as activity, for the idle timeout
    if (anyPressed(buttons)) {
        lastActivityMs = millis();
    }

    // If an I2C transfer timed out (noise on the bus, a device holding SDA),
    // the bus has already been recovered: resend everything to the displays,
    // since the glitched transfer may have been a command or a frame.
    // Game time is unaffected (it's counted with millis()).
    if (i2cCheckAndRecover()) {
        displaysWake();
        d1.setBrightness(DISPLAY_ON);
        d2.setBrightness(DISPLAY_ON);
        d1.writeDisplay();
        d2.writeDisplay();
#if I2C_GLITCH_BEEP
        i2cGlitchSound();   // diagnostic: each beep is a freeze that was avoided
#endif
    }

    rtcUpdate();  // throttled internally; no-op if no RTC was found

    if (buttons.resetHeld && !isRunning()) {
        resetToSelectDuration(d1, d2);
    }

    if (isRunning()) {
        lastRunningMs = millis();  // used to calculate idle timeout
    }

    // will sleep if idle for too long and not running (wakes up on any button press)
    // if the clock was running, and just changed state automatically (game over), it will wait IDLE_TIMEOUT_MS
    // before sleeping, to give the user a chance to see the result and hear the game over tune.
    if (!sleeping && !isRunning()
                  && millis() - lastActivityMs > IDLE_TIMEOUT_MS
                  && millis() - lastRunningMs > IDLE_TIMEOUT_MS) {
        goToSleep(d1, d2, sleeping, justWokeUp, lastActivityMs,
                  isSelectingDuration(), getPresetIndex(), getPresetTimeMs(),
                  getPlayerTime(PLAYER_1), getPlayerTime(PLAYER_2));
    }

    if (justWokeUp) {
        justWokeUp = false;
        rtcNotifyWake();    // necessary because RTC is powered independently.
        awaitingButtonRelease = true;  // swallow whichever button(s) caused the wake
    } else if (awaitingButtonRelease) { // Woke up, but button may not have been released yet
        // Ignore all button (not lever) activity until everything is released, so the
        // press that woke the clock — and its eventual release — can't
        // also be interpreted as a deliberate press by the state machine.
        if (!anyControlDown(buttons)) {
            awaitingButtonRelease = false;
        }
    } else { 
        clockUpdate(buttons, d1, d2);
    }

    // PAUSE LED: on while PAUSED or showing the move-info screen (which is
    // just a brief detour off PAUSED, not a real gameplay state), off in
    // every other state and while sleeping (goToSleep() also turns it off
    // before it blocks, since this line won't run again until after the
    // clock wakes).
    digitalWrite(LED_PAUSE, ((isPaused() || isShowingMoveInfo()) && !sleeping) ? HIGH : LOW);

    delay(40);

    noTone(BUZZER);
}