/* ================================================================
 * preset_editor.h — Digit-by-digit editor for the custom preset
 *
 * The user sets hours, minutes and bonus seconds one digit at a time,
 * while the digit being edited flashes. This module keeps the digits
 * and draws them; saving is done by presets.cpp. game.cpp decides when
 * to open the editor and what happens after it finishes.
 * ================================================================ */
#pragma once

#include <Adafruit_LEDBackpack.h>

// Starts editing at the first digit, showing the saved custom preset.
void openPresetEditor(Adafruit_7segment &d1, Adafruit_7segment &d2);

// Call once per loop while the editor is open. Each argument is true only
// in the loop where that button was pressed: + and - change the flashing
// digit, and next moves to the following one. Returns true when next is
// pressed on the last digit: the preset has been saved and selected.
bool updatePresetEditor(bool nextPressed, bool plusPressed, bool minusPressed,
                        Adafruit_7segment &d1, Adafruit_7segment &d2);
