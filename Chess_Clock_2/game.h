/* ================================================================
 * game.h — Game state machine (what each button and the lever do in each state)
 *
 * Everything about the clock's internal state is kept
 * private to game.cpp. The .ino only drives this through the small
 * API below and never needs to know the state machine's shape.
 *
 * Created by Helder da Rocha on 12/07/26.
================================================================ */

//#ifndef CHESS_CLOCKS_ARDUINO_GAME_H
//#define CHESS_CLOCKS_ARDUINO_GAME_H
//#endif //CHESS_CLOCKS_ARDUINO_GAME_H
#pragma once

#include <Adafruit_LEDBackpack.h>
#include "buttons.h"

// Getters used by loop() for idle/sleep timing and to redraw after waking
bool isRunning();
bool isSelectingDuration();
bool isPaused();

// True while the clock is showing the move-count/total-time screen (see
// showGameStats() in display.h), i.e. the brief MINUS_BTN-triggered screen
// reachable from PAUSED. loop() also treats this like PAUSED for the
// PAUSE LED, since the game is still effectively paused, not running.
bool isShowingMoveInfo();

// Loads the saved presets (see presets.h), applies the selected one, draws the
// preset-selection screen, and enters the initial state. Call once from
// setup(), after the displays are initialized.
void clockInit(Adafruit_7segment &d1, Adafruit_7segment &d2);

// Re-applies the current preset, redraws the preset-selection screen, plays
// the mode-change sound, and returns to preset-selection. Used by the +/-
// long-press reset combo.
void resetToSelectDuration(Adafruit_7segment &d1, Adafruit_7segment &d2);

// Advances the game state machine by one step. Call once per loop() with that
// loop's button events (skip it right after waking from sleep).
void clockUpdate(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2);
