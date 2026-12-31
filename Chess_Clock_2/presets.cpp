//
// Created by Helder da Rocha on 31/12/26.
//

#include <Arduino.h>
#include "presets.h"
#include "storage.h"    // portable EEPROM wrapper (AVR EEPROM / ESP32 flash emulation)

// Saved settings owned by this module. Address 1 belongs to sound.cpp.
#define EEPROM_PRESET_ADDR         0   // selected preset
#define EEPROM_CUSTOM_MINUTES_ADDR 2   // custom preset: minutes (0-599, two bytes: 2 and 3)
#define EEPROM_CUSTOM_BONUS_ADDR   4   // custom preset: bonus seconds (0-59)

// Factory presets, in order of increasing total time, as the user scrolls
// through them with + and -: {minutes, bonus seconds}.
static const TimePreset factoryPresets[] = {
    {1, 0}, {1, 1}, {2, 0}, {2, 1},             // bullet
    {3, 0}, {3, 2}, {5, 0}, {5, 3},             // blitz
    {10, 0}, {10, 5}, {15, 0}, {15, 10},        // rapid
    {25, 0}, {25, 10}, {30, 0}, {30, 15},
    {45, 0}, {45, 30}, {60, 0}, {60, 30},       // classical
    {90, 0}, {90, 30}
};
static const uint8_t FACTORY_COUNT = sizeof(factoryPresets) / sizeof(factoryPresets[0]);

// The custom preset comes right after the factory ones. It stays at 0:00
// until the user saves one.
static const uint8_t CUSTOM_PRESET = FACTORY_COUNT;
static const uint8_t PRESET_COUNT  = FACTORY_COUNT + 1;
static TimePreset customPreset = {0, 0};

static uint8_t selected = 9;    // on a new clock: 10:05

void presetsInit() {
    uint8_t stored = storageRead(EEPROM_PRESET_ADDR);
    if (stored < PRESET_COUNT)
        selected = stored;

    // An erased EEPROM reads 0xFF per byte (65535 minutes, 255 seconds).
    // Both fail this check, so a clock that never saved one keeps 0:00.
    uint16_t minutes;
    storageGet(EEPROM_CUSTOM_MINUTES_ADDR, minutes);
    uint8_t bonus = storageRead(EEPROM_CUSTOM_BONUS_ADDR);
    if (minutes <= 599 && bonus <= 59) {
        customPreset.minutes = minutes;
        customPreset.bonus = bonus;
    }
}

const TimePreset &getPreset() {
    return selected == CUSTOM_PRESET ? customPreset : factoryPresets[selected];
}

uint8_t getPresetIndex() { return selected; }

unsigned long getPresetTimeMs() {
    const TimePreset &p = getPreset();
    return (p.minutes * 60UL + p.bonus) * 1000UL;
}

void selectNextPreset()     { selected = (selected + 1) % PRESET_COUNT; }
void selectPreviousPreset() { selected = (selected + PRESET_COUNT - 1) % PRESET_COUNT; }
void savePresetSelection()  { storageUpdate(EEPROM_PRESET_ADDR, selected); }

const TimePreset &getCustomPreset() { return customPreset; }

void saveCustomPreset(uint16_t minutes, uint8_t bonus) {
    customPreset.minutes = minutes;
    customPreset.bonus = bonus;
    storagePut(EEPROM_CUSTOM_MINUTES_ADDR, minutes);
    storageUpdate(EEPROM_CUSTOM_BONUS_ADDR, bonus);

    selected = CUSTOM_PRESET;
    savePresetSelection();
}