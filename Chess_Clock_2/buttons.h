/* ================================================================
 * buttons.h — Control buttons and player lever
 *
 * Reads the five inputs once per loop and turns them into events:
 * pressed, released, held for a while. What each event does is decided
 * elsewhere (game.cpp and the .ino). The pins are in config.h, and the
 * long-press times are at the top of buttons.cpp.
 * ================================================================ */
#pragma once

struct Button {
    bool down;          // is down now
    bool pressed;       // went down in this loop
    bool released;      // went up in this loop
    bool held;          // reached its long-press time in this loop (true once per press)
    bool longPress;     // the latest press was a long one; still true when it's released
};

struct Buttons {
    Button pause, plus, minus;
    Button lever1, lever2;      // each player's side of the seesaw (no long press)
    bool resetHeld;             // + and - were held down together long enough (true once)
};

// Sets up the pins. Call once from setup().
void buttonsInit();

// Reads all inputs. Call once at the start of each loop() and use the
// result for the whole loop, so everything sees the same instant.
const Buttons &readButtons();

// For waking up and the idle timeout:
bool anyPressed(const Buttons &b);          // a button or the lever was pressed in this loop
bool anyControlDown(const Buttons &b);      // PAUSE, + or - is down (the lever always has one side down)
