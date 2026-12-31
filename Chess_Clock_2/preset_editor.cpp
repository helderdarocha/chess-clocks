#include <Arduino.h>
#include "preset_editor.h"
#include "presets.h"    // reads and saves the custom preset
#include "display.h"    // showPresetEditDisplay() and the PRESET_EDIT_* digit positions
#include "sound.h"      // buzzer tones

#define BLINK_MS 300UL

// The five digits, indexed by the PRESET_EDIT_* constants in display.h:
// H:MM on display 1, SS (bonus) on display 2.
static const uint8_t DIGIT_COUNT = PRESET_EDIT_BONUS_ONES + 1;
static const uint8_t maxDigit[DIGIT_COUNT] = { 9, 5, 9, 5, 9 };
static uint8_t digits[DIGIT_COUNT];

static uint8_t current;             // digit being edited
static bool blinkOn;                // is it visible right now?
static unsigned long blinkMs;       // when it last appeared or disappeared

// Draws all digits. The current one is shown or hidden according to `visible`.
static void draw(bool visible, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    blinkOn = visible;
    blinkMs = millis();
    showPresetEditDisplay(current,
                          digits[PRESET_EDIT_HOURS], digits[PRESET_EDIT_MIN_TENS], digits[PRESET_EDIT_MIN_ONES],
                          digits[PRESET_EDIT_BONUS_TENS], digits[PRESET_EDIT_BONUS_ONES], visible, d1, d2);
}

static void save() {
    uint16_t minutes = digits[PRESET_EDIT_HOURS] * 60 + digits[PRESET_EDIT_MIN_TENS] * 10 + digits[PRESET_EDIT_MIN_ONES];
    uint8_t bonus = digits[PRESET_EDIT_BONUS_TENS] * 10 + digits[PRESET_EDIT_BONUS_ONES];
    saveCustomPreset(minutes, bonus);   // also selects it
}

void openPresetEditor(Adafruit_7segment &d1, Adafruit_7segment &d2) {
    const TimePreset &custom = getCustomPreset();   // 0-599 minutes, 0-59 seconds
    digits[PRESET_EDIT_HOURS]      = custom.minutes / 60;
    digits[PRESET_EDIT_MIN_TENS]   = (custom.minutes % 60) / 10;
    digits[PRESET_EDIT_MIN_ONES]   = (custom.minutes % 60) % 10;
    digits[PRESET_EDIT_BONUS_TENS] = custom.bonus / 10;
    digits[PRESET_EDIT_BONUS_ONES] = custom.bonus % 10;

    current = PRESET_EDIT_HOURS;
    draw(true, d1, d2);
}

bool updatePresetEditor(bool nextPressed, bool plusPressed, bool minusPressed,
                        Adafruit_7segment &d1, Adafruit_7segment &d2) {
    // Flash the current digit at a steady rate
    if (millis() - blinkMs >= BLINK_MS)
        draw(!blinkOn, d1, d2);

    // + and - wrap around: after the highest value comes 0, and vice versa
    if (plusPressed || minusPressed) {
        clickSound();
        uint8_t &digit = digits[current];
        uint8_t highest = maxDigit[current];
        if (plusPressed)
            digit = (digit >= highest) ? 0 : digit + 1;
        else
            digit = (digit == 0) ? highest : digit - 1;
        draw(true, d1, d2);     // show the new value at once, even if it was in the hidden half of the flash
    }

    if (nextPressed) {
        clickSound();
        if (current == DIGIT_COUNT - 1) {
            save();
            return true;
        }
        current++;
        draw(true, d1, d2);
    }
    return false;
}
