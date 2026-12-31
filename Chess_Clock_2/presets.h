/* ================================================================
 * presets.h — Time controls (factory presets + the user's custom one)
 *
 * Owns the list of presets, which one is selected, and saving both the
 * selection and the custom preset. It knows nothing about the game in
 * progress, the displays or the buttons: game.cpp asks it for the
 * selected time control and tells it what the user picked.
 *
 * To add a factory preset, add one line to the table in presets.cpp.
 * ================================================================ */
#pragma once

#include <Arduino.h>

struct TimePreset {
    uint16_t minutes;
    uint8_t bonus;      // seconds
};

// Loads the saved selection and custom preset. Call once at startup,
// after storageBegin().
void presetsInit();

// The selected preset: its values, its number (as shown on display 1), and
// its minutes + bonus in ms (as shown on display 2).
const TimePreset &getPreset();
uint8_t getPresetIndex();
unsigned long getPresetTimeMs();

// Move the selection, wrapping around at both ends. Nothing is saved until
// savePresetSelection(), so scrolling doesn't wear the EEPROM/flash.
void selectNextPreset();
void selectPreviousPreset();
void savePresetSelection();

// The custom preset is always the last one. Saving it also selects it.
const TimePreset &getCustomPreset();
void saveCustomPreset(uint16_t minutes, uint8_t bonus);