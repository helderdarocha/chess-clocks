#include <Arduino.h>
#include "battery.h"
#include "config.h"
#include "sound.h"
#include "power.h"     // displaysStandby()

// Only this module needs to remember when it last checked.
static unsigned long lastBattCheckMs = 0;

#if defined(ARDUINO_ARCH_ESP32)
#include <esp_sleep.h>

/*
 * ESP32: the battery is read directly on BATT_SENSE (A0) through a 1:2
 * divider (2x 200k from BAT+ to GND). analogReadMilliVolts() uses the
 * chip's factory ADC calibration. 16 readings are averaged because the
 * ESP32 ADC is noisy.
 */
long readVCC_mV() {
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++)
        sum += analogReadMilliVolts(BATT_SENSE);
    return (long)(2 * sum / 16);
}
#elif defined(ARDUINO_ARCH_SAMD)
/*
 * SAMD21: the battery is read on BATT_SENSE (A0) through a divider
 * (see BATT_DIVIDER_* in config.h), against the internal 1.0V bandgap
 * reference. A VDD-based reference would make the reading drift once the
 * 3.3V regulator starts dropping out at low battery.
 */
long readVCC_mV() {
    analogReadResolution(12);
    analogReference(AR_INTERNAL1V0);
    analogRead(BATT_SENSE);                  // first conversion after a reference change is discarded
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++)
        sum += analogRead(BATT_SENSE);
    analogReference(AR_DEFAULT);
    // mV at the pin = raw * 1000 / 4095, then undo the divider.
    uint32_t pin_mV = (sum / 16) * 1000UL / 4095UL;
    return (long)(pin_mV * (BATT_DIVIDER_TOP_K + BATT_DIVIDER_BOTTOM_K) / BATT_DIVIDER_BOTTOM_K);
}
#else
/*
 * This function measures the precise operating voltage (VCC) of an AVR microcontroller (Arduino)
 * without using any external components or pins. It works backwards by measuring a known
 * internal 1.1V reference voltage using VCC as the analog benchmark.
 */
long readVCC_mV() {
    // _BV is a bit value macro that shifts 1 to the left by the given number of bits.
    // ADMUX is the ADC Multiplexer Selection Register, which selects the input channel for the ADC.
    // REFS0 selects VCC as the reference voltage, and MUX3, MUX2, MUX1 select the internal 1.1V reference channel.
    ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
    delay(2);                      // let reference settle
    ADCSRA |= _BV(ADSC);           // start conversion (ADCSRA is the ADC Control and Status Register A)
    while (bit_is_set(ADCSRA, ADSC));  // wait till conversion is complete (ADSC bit is cleared when done)
    // VCC (mV) = 1100 * 1024 / ADC
    return 1125300L / ADC;     // 1100 * 1023 ≈ 1125300
}
#endif

// Three beeps, used both by the startup warning and the periodic check.
static void lowBatteryBeep() {
    for (int i = 0; i < 3; i++) {
        lowBatterySound();
        delay(220);
    }
}

#ifdef BATT_CUTOFF_MV
// The XIAO has a charger but no over-discharge protection, so below
// BATT_CUTOFF_MV the clock shows "bAtt oFF" and powers itself down
// (deep sleep, no wake source; turn the power switch off and on, or plug
// in USB and reset, to restart). Deep sleep still draws a few tens of uA,
// so this only buys time: charge the clock soon.
static void batteryShutdown(Adafruit_7segment *d1, Adafruit_7segment *d2) {
    if (d1 && d2) {
        d1->clear();
        d1->writeDigitRaw(0, 0x7C); d1->writeDigitRaw(1, 0x77);   // b A
        d1->writeDigitRaw(3, 0x78); d1->writeDigitRaw(4, 0x78);   // t t
        d1->writeDisplay();
        d2->clear();
        d2->writeDigitRaw(0, 0x5C); d2->writeDigitRaw(1, 0x71);   // o F
        d2->writeDigitRaw(3, 0x71);                               // F
        d2->writeDisplay();
    }
    lowBatteryBeep();
    delay(3000);
    if (d1 && d2) {
        d1->clear(); d1->setBrightness(0); d1->writeDisplay();
        d2->clear(); d2->setBrightness(0); d2->writeDisplay();
        displaysStandby();
    }
    esp_deep_sleep_start();
}
static Adafruit_7segment *cutoffD1 = nullptr, *cutoffD2 = nullptr;
#endif

void checkBatteryAtStartup(Adafruit_7segment &d1, Adafruit_7segment &d2) {
#ifdef BATT_CUTOFF_MV
    cutoffD1 = &d1; cutoffD2 = &d2;   // remembered for the periodic check
    if (readVCC_mV() < BATT_CUTOFF_MV) batteryShutdown(&d1, &d2);
#endif
    // Display test: every segment, colon and decimal point lit on both
    // displays. Besides showing that all segments work, it loads the
    // battery at least as much as normal play does, so the measurement
    // below matches what the in-use check will see later.
    for (uint8_t pos = 0; pos <= 4; pos++) {
        if (pos == 2) continue;          // position 2 is the colon
        d1.writeDigitRaw(pos, 0xFF);
        d2.writeDigitRaw(pos, 0xFF);
    }
    d1.drawColon(true);  d2.drawColon(true);
    d1.writeDisplay();   d2.writeDisplay();
    delay(400);                          // let the battery settle under load
    long loaded_mV = readVCC_mV();
    d1.clear(); d1.writeDisplay();
    d2.clear(); d2.writeDisplay();

    // Warn BATT_STARTUP_MARGIN_MV above the in-use threshold, so the
    // displayed warning comes before the in-use beeps (see config.h).
    if (loaded_mV >= BATT_STARTUP_WARN_MV) return;

    // Display-only warning: no beep here. With a weak battery, the buzzer's
    // current can pull the supply under the brown-out level and reset the
    // chip, which would land right back here and beep again: a reset loop
    // that makes the clock look dead. The periodic check in checkBattery()
    // still beeps once the clock is running (below BATT_WARN_MV).

    for (int i = 0; i < 2; i++) {
        // "BAtt" on display 1, "Lo--" on display 2
        d1.clear();
        d1.writeDigitRaw(0, 0x7C);  // b
        d1.writeDigitRaw(1, 0x77);  // A
        d1.writeDigitRaw(3, 0x78);  // t
        d1.writeDigitRaw(4, 0x78);  // t
        d1.drawColon(false);
        d1.writeDisplay();

        d2.clear();
        d2.writeDigitRaw(0, 0x38);  // L
        d2.writeDigitRaw(1, 0x5C);  // o
        d2.writeDigitRaw(3, 0x40);  // -
        d2.writeDigitRaw(4, 0x40);  // -
        d2.drawColon(false);
        d2.writeDisplay();

        delay(700);                 // show the warning (was: beep)

        // blank both displays between flashes
        d1.clear(); d1.writeDisplay();
        d2.clear(); d2.writeDisplay();
        delay(300);
    }
}

// Call periodically (e.g. once per loop) during RUNNING/PAUSED.
// See config.h to adjust BATT_CHECK_MS and BATT_WARN_MV.
void checkBattery() {
    unsigned long now = millis();
    if (now - lastBattCheckMs < BATT_CHECK_MS)
        return;
    lastBattCheckMs = now;
    long mv = readVCC_mV();
#ifdef BATT_CUTOFF_MV
    if (mv < BATT_CUTOFF_MV)
        batteryShutdown(cutoffD1, cutoffD2);
#endif
    if (mv < BATT_WARN_MV)
        lowBatteryBeep();
}
