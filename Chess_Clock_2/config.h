/* ================================================================
 * config.h — Hardware configuration
 * Created by Helder da Rocha on 11/07/26.
 *
 * These values may change between physical clock builds (battery type, LED color, wiring).
 * Set MODEL below to match the physical unit — everything else in this file
 * is derived from it automatically.
 *
 * Currently we have:
 * - Chess clock CMX-1 - Not supported
 * - Chess clock CMX-2 - 2 AA batteries and blue display + Arduino Nano
 * - Chess clock CMX-3W - 1 LiPo battery and white display + Arduino Pro Mini
 * - Chess clock CMX-3Y - 1 LiPo battery and yellow display + Arduino Pro Mini
 * - Chess clock CMX-4  - 1 LiPo battery + Seeed XIAO ESP32-C6 (onboard charger, no RTC)
 * - Chess clock CMX-5  - 1 LiPo battery + TP4056 + Seeed XIAO SAMD21 (no RTC)
 *
 * With PlatformIO, MODEL is set per build target in platformio.ini
 * (e.g. `pio run -e cmx4`), so this file needs no editing. In the Arduino
 * IDE, change the default MODEL below.
 * ================================================================ */

//#ifndef CHESS_CLOCKS_ARDUINO_CONFIG_H
//#define CHESS_CLOCKS_ARDUINO_CONFIG_H
//#endif //CHESS_CLOCKS_ARDUINO_CONFIG_H
#pragma once

#include <Arduino.h>

/* ----- CHOOSE THE CLOCK MODEL! -----
 * This is the only line you should need to change. Power source (and its
 * low-battery threshold) and display LED color/brightness are all derived
 * automatically from the model below — see the "Derived from MODEL" blocks
 * further down. Don't set POWER_SOURCE or DISPLAY_LED_COLOR directly.
 */
#define CMX_1   1   // Not supported
#define CMX_2   2   // 3x AA batteries, blue display, Arduino Nano
#define CMX_3W  3   // LiPo battery, white display, Arduino Pro Mini
#define CMX_3Y  4   // LiPo battery, yellow display, Arduino Pro Mini
#define CMX_4   5   // LiPo battery, Seeed XIAO ESP32-C6
#define CMX_5   6   // LiPo battery, Seeed XIAO SAMD21

// Default model, used only when the build doesn't pass -DMODEL=... (Arduino IDE).
// **** CHANGE THIS LINE when building in the Arduino IDE ****
#ifndef MODEL
  #define MODEL CMX_3Y
#endif

// Catch the most likely mistake: wrong board selected for the model.
#if MODEL == CMX_2 || MODEL == CMX_3W || MODEL == CMX_3Y
  #if !defined(ARDUINO_ARCH_AVR)
    #error "CMX_2/CMX_3W/CMX_3Y need an AVR board (Nano / Pro Mini 3.3V 8MHz)"
  #endif
#elif MODEL == CMX_4
  #if !defined(ARDUINO_ARCH_ESP32)
    #error "CMX_4 needs the Seeed XIAO ESP32C6 board"
  #endif
#elif MODEL == CMX_5
  #if !defined(ARDUINO_ARCH_SAMD)
    #error "CMX_5 needs the Seeed XIAO SAMD21 board"
  #endif
#endif

/* ---------------- Power source ---------------- */
#define BATT_3XAA  1   // 3x AA (Alkaline ~4.5V or NiMH ~3.6V full charge)
#define BATT_LIPO  2   // Single internal LiOn/LiPo cell, 3.7V nominal
#define BATT_LIPO_DIRECT 3 // LiPo cell measured directly through a 1:2 divider on BATT_SENSE (ESP32)
#define BATT_LIPO_SAMD   4 // LiPo cell (via TP4056 module) measured through a ~1:5 divider on BATT_SENSE (SAMD21)

// Derived from MODEL above — do not edit these two lines directly.
#if MODEL == CMX_2
  #define POWER_SOURCE  BATT_3XAA
#elif MODEL == CMX_3W || MODEL == CMX_3Y
  #define POWER_SOURCE  BATT_LIPO
#elif MODEL == CMX_4
  #define POWER_SOURCE  BATT_LIPO_DIRECT
#elif MODEL == CMX_5
  #define POWER_SOURCE  BATT_LIPO_SAMD
#else
  #error "Unsupported or unset MODEL in config.h (CMX_1 is not supported; pick CMX_2, CMX_3W, or CMX_3Y)"
#endif

// Low battery threshold, considering ~1.1V AREF and protection circuit drop
#if POWER_SOURCE == BATT_3XAA
  #define BATT_WARN_MV  2950L   // 3 AA batteries + Schottky diode (~3.0V on VCC pin at minimum)
#elif POWER_SOURCE == BATT_LIPO
  #define BATT_WARN_MV  3050L   // Internal Molicell M35A 3.7V LiOn (~2.7V on VCC pin at minimum)
#elif POWER_SOURCE == BATT_LIPO_DIRECT
  // Here the cell itself is measured (not VCC after a regulator/diode).
  // Below ~3.4V the XIAO's 3.3V regulator starts to drop out.
  #define BATT_WARN_MV    3450L  // start beeping
  #define BATT_CUTOFF_MV  3250L  // show "bAtt oFF" and go to deep sleep to protect the cell
#elif POWER_SOURCE == BATT_LIPO_SAMD
  // The cell is measured directly. The TP4056 module's protection chip
  // handles over-discharge, so there's only a warning here.
  #define BATT_WARN_MV    3450L
  // Divider: 390k from battery+ to A0, 100k from A0 to GND (100nF across the 100k).
  // Ratio = (390 + 100) / 100. Measured against the SAMD21's internal 1.0V reference,
  // so the reading doesn't depend on the 3.3V regulator.
  #define BATT_DIVIDER_TOP_K     390L
  #define BATT_DIVIDER_BOTTOM_K  100L
#else
  #error "POWER_SOURCE not set in config.h"
#endif

// The power-on check shows "bAtt Lo--" this much ABOVE BATT_WARN_MV, so players
// see the warning on the displays at power-on before the in-use beeps start.
// It is measured with every display segment lit (a brief display test), i.e.
// under at least as much load as during play. Raise it for an earlier warning.
#define BATT_STARTUP_MARGIN_MV  150L
#define BATT_STARTUP_WARN_MV    (BATT_WARN_MV + BATT_STARTUP_MARGIN_MV)

// Periodic battery check interval (ms). Checked at startup and then at most once every BATT_CHECK_MS.
#define BATT_CHECK_MS  60000UL   // 60 seconds

/* ---------------- Display ---------------- */
// Select the LED color used by THIS unit's displays.
#define DISPLAY_LED_WHITE  1
#define DISPLAY_LED_BLUE   2
#define DISPLAY_LED_YELLOW 3
#define DISPLAY_LED_FULL   0

// **** DEPENDS on MODEL — derived below, do not edit directly ****
#if MODEL == CMX_2
  #define DISPLAY_LED_COLOR  DISPLAY_LED_BLUE
#elif MODEL == CMX_3W
  #define DISPLAY_LED_COLOR  DISPLAY_LED_WHITE
#elif MODEL == CMX_3Y
  #define DISPLAY_LED_COLOR  DISPLAY_LED_YELLOW
#elif MODEL == CMX_4
  #define DISPLAY_LED_COLOR  DISPLAY_LED_WHITE   // <-- set to the color of this unit's displays
#elif MODEL == CMX_5
  #define DISPLAY_LED_COLOR  DISPLAY_LED_WHITE   // <-- set to the color of this unit's displays
#else
  #error "Unsupported or unset MODEL in config.h (CMX_1 is not supported; pick CMX_2, CMX_3W, or CMX_3Y)"
#endif

// Brightness actually applied at runtime via setBrightness(); differs by LED color.
#if DISPLAY_LED_COLOR == DISPLAY_LED_WHITE
  #define DISPLAY_ON 15
#elif DISPLAY_LED_COLOR == DISPLAY_LED_BLUE
  #define DISPLAY_ON 15
#elif DISPLAY_LED_COLOR == DISPLAY_LED_YELLOW
  #define DISPLAY_ON 15  
#elif DISPLAY_LED_COLOR == DISPLAY_LED_FULL
  #define DISPLAY_ON 15
#else
  #error "DISPLAY_LED_COLOR not set in config.h"
#endif

// Used to turn off the displays
#define DISPLAY_OFF 0

// I2C addresses of the two 7-segment displays. Do not change (unless you know what you're doing).
#define DISPLAY_ADDRESS_1 0x70
#define DISPLAY_ADDRESS_2 0x71

/* ---------------- Sound ---------------- */
// Select what plays when a player's time runs out (see gameOverTune() in sound.cpp).
#define GAME_OVER_TUNE   1   // the full melody (default, unchanged)
#define GAME_OVER_BEEPS  2   // three long beeps, for those who find the melody annoying

// **** UNCOMMENT THE REQUIRED LINE ****
#define GAME_OVER_SOUND      GAME_OVER_TUNE    // <-- CHANGE
//#define GAME_OVER_SOUND      GAME_OVER_BEEPS   // <-- CHANGE

// Sounds can be turned off completely (for tournaments), pressing the "-" button for 3 seconds while PAUSED.
// The buzzer may still be used for low-battery warnings even if sound is off.

/* ---------------- Pins ---------------- */
#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_SAMD)
// Seeed XIAO ESP32-C6 and XIAO SAMD21 use the same pin layout.
// On the SAMD21, each of the five inputs is on its own external-interrupt
// line (EXTINT 4, 10, 11, 7, 5), which sleep/wake needs.
//
// ESP32-C6 notes: Always use the Dx names: raw numbers are GPIO numbers on
// the ESP32 (e.g. GPIO12/13 are the USB lines, GPIO3/14 drive the antenna switch).
// I2C uses the board defaults: SDA = D4 (GPIO22), SCL = D5 (GPIO23).
#define BATT_SENSE A0   // D0 - battery through a divider (C6: 2x 200k; SAMD21: 390k/100k)

#define PAUSE_BTN  D1   // GPIO1 (low-power GPIO: could wake the chip from deep sleep)
#define PLY1       D2   // GPIO2
#define PLY2       D3   // GPIO21
//                 D4, D5 = I2C
//                 D6 = GPIO16 / UART TX - left free (prints boot messages at reset)
#define BUZZER     D7   // GPIO17
#define PLUS_BTN   D8   // GPIO19
#define MINUS_BTN  D9   // GPIO20
#define LED_PAUSE  D10  // GPIO18 - optional pause LED (with resistor), may be left unconnected

#else
// Arduino Pro Mini / Nano
// Reserved for pause LED if present
#define LED_PAUSE 3

// Player levers
#define PLY1      4
#define PLY2      5

// Reserved for player LEDs if present
#define LED_PLY1 6
#define LED_PLY2 7

// Control buttons
#define PAUSE_BTN 8
#define PLUS_BTN  12
#define MINUS_BTN 15

#define BUZZER    11
#endif


/* ---------------- I2C diagnostics ---------------- */
// On the AVR clocks, a glitched I2C transfer used to freeze the clock; now it
// is abandoned after a timeout and the bus is recovered (see i2c_guard.cpp).
// With this set to 1, each recovery gives a very short high beep (only if
// sound is on), so you can tell whether it is happening. Set to 0 once you're
// confident, or for tournaments.
#define I2C_GLITCH_BEEP 1

/* ---------------- Power saving ---------------- */
// Determines how long the clock can be idle (not RUNNING) before going to sleep.
#define IDLE_TIMEOUT_MS 300000UL  // 5 minutes