#include <Arduino.h>
#include "buttons.h"
#include "config.h"     // pins

// How long each long press takes
#define PAUSE_HOLD_MS 2000UL    // time adjustment, or custom preset editor
#define SOUND_HOLD_MS 3000UL    // + or - alone: sound on/off
#define RESET_HOLD_MS 1000UL    // + and - together: back to the preset selection

static Buttons buttons;         // all false at startup: nothing is down

static unsigned long pauseSince, plusSince, minusSince;     // when each press began
static unsigned long comboSince;                            // when + and - began to be held together
static bool comboDown = false, comboFired = false;

void buttonsInit() {
    static const uint8_t pins[] = { PAUSE_BTN, PLUS_BTN, MINUS_BTN, PLY1, PLY2 };
    for (uint8_t pin : pins)
        pinMode(pin, INPUT_PULLUP);
}

// Inputs have pull-ups, so LOW means the button is down.
static void readButton(Button &b, uint8_t pin) {
    bool wasDown = b.down;
    b.down = digitalRead(pin) == LOW;
    b.pressed  = b.down && !wasDown;
    b.released = !b.down && wasDown;
}

// Long press: `held` is true once, `longPress` stays true until the next press.
static void updateHold(Button &b, unsigned long &since, unsigned long holdMs) {
    if (b.pressed) {
        since = millis();
        b.longPress = false;
    }
    b.held = b.down && !b.longPress && millis() - since >= holdMs;
    if (b.held)
        b.longPress = true;
}

static void updateResetCombo() {
    bool wasDown = comboDown;
    comboDown = buttons.plus.down && buttons.minus.down;
    if (comboDown && !wasDown) {
        comboSince = millis();
        comboFired = false;
    }
    buttons.resetHeld = comboDown && !comboFired && millis() - comboSince >= RESET_HOLD_MS;
    if (buttons.resetHeld)
        comboFired = true;
}

const Buttons &readButtons() {
    readButton(buttons.pause, PAUSE_BTN);
    readButton(buttons.plus, PLUS_BTN);
    readButton(buttons.minus, MINUS_BTN);
    readButton(buttons.lever1, PLY1);
    readButton(buttons.lever2, PLY2);

    updateHold(buttons.pause, pauseSince, PAUSE_HOLD_MS);
    updateHold(buttons.plus, plusSince, SOUND_HOLD_MS);
    updateHold(buttons.minus, minusSince, SOUND_HOLD_MS);
    updateResetCombo();
    return buttons;
}

bool anyPressed(const Buttons &b) {
    return b.pause.pressed || b.plus.pressed || b.minus.pressed || b.lever1.pressed || b.lever2.pressed;
}

bool anyControlDown(const Buttons &b) {
    return b.pause.down || b.plus.down || b.minus.down;
}
