/* ================================================================
 * storage.h — Portable persistent settings (preset, custom preset, sound)
 *
 * The settings live in a small RAM copy that is loaded once at startup
 * and saved whenever something actually changes. Only the load/save
 * step differs per board (see storage.cpp):
 *   - AVR (Pro Mini, Nano): real EEPROM, same addresses as before, so
 *     existing clocks keep their saved settings.
 *   - ESP32: EEPROM emulated in flash (NVS).
 *   - SAMD21: EEPROM emulated in flash (FlashStorage_SAMD). Note that
 *     uploading a new sketch erases it.
 * A never-saved store reads 0xFF on every board, so the existing
 * "never saved" checks in presets.cpp and sound.cpp keep working.
 * ================================================================ */
#pragma once

#include <Arduino.h>

#define STORAGE_SIZE 16   // bytes 0..5 are used today (see presets.cpp, sound.cpp)

// Call once at the top of setup(), before anything reads the settings.
void storageBegin();

// Reads one byte.
uint8_t storageRead(int addr);

// Writes bytes and saves them, but only if something changed
// (like AVR EEPROM.update(), so flash/EEPROM isn't worn needlessly).
void storageWriteBytes(int addr, const uint8_t *data, size_t len);

inline void storageUpdate(int addr, uint8_t value) {
    storageWriteBytes(addr, &value, 1);
}

// Like EEPROM.get() / EEPROM.put().
template <typename T>
void storageGet(int addr, T &value) {
    uint8_t *p = (uint8_t *)&value;
    for (size_t i = 0; i < sizeof(T); i++)
        p[i] = storageRead(addr + i);
}

template <typename T>
void storagePut(int addr, const T &value) {
    storageWriteBytes(addr, (const uint8_t *)&value, sizeof(T));
}
