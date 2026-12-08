#include <Arduino.h>
#include <string.h>
#include "storage.h"

#if defined(ARDUINO_ARCH_SAMD)
  // Must be included in exactly one file (it defines the flash storage).
  #include <FlashStorage_SAMD.h>
#else
  #include <EEPROM.h>
#endif

// RAM copy of the settings.
static uint8_t shadow[STORAGE_SIZE];

/* ---------- Board-specific load/save ---------- */

static void load() {
#if defined(ARDUINO_ARCH_AVR)
    for (int i = 0; i < STORAGE_SIZE; i++)
        shadow[i] = EEPROM.read(i);
#elif defined(ARDUINO_ARCH_ESP32)
    EEPROM.begin(STORAGE_SIZE);          // a fresh store reads 0xFF
    for (int i = 0; i < STORAGE_SIZE; i++)
        shadow[i] = EEPROM.read(i);
#elif defined(ARDUINO_ARCH_SAMD)
    EEPROM.setCommitASAP(false);         // we decide when to write flash
    if (EEPROM.isValid())
        EEPROM.get(0, shadow);
    else
        memset(shadow, 0xFF, sizeof(shadow));  // never saved: behave like an erased EEPROM
#else
  #error "storage.cpp: unsupported architecture"
#endif
}

static void save() {
#if defined(ARDUINO_ARCH_AVR)
    for (int i = 0; i < STORAGE_SIZE; i++)
        EEPROM.update(i, shadow[i]);     // writes only the bytes that changed
#elif defined(ARDUINO_ARCH_ESP32)
    for (int i = 0; i < STORAGE_SIZE; i++)
        EEPROM.write(i, shadow[i]);
    EEPROM.commit();
#elif defined(ARDUINO_ARCH_SAMD)
    EEPROM.put(0, shadow);
    EEPROM.commit();
#endif
}

/* ---------- Public API ---------- */

void storageBegin() {
    load();
}

uint8_t storageRead(int addr) {
    if (addr < 0 || addr >= STORAGE_SIZE) return 0xFF;
    return shadow[addr];
}

void storageWriteBytes(int addr, const uint8_t *data, size_t len) {
    if (addr < 0 || addr + (int)len > STORAGE_SIZE) return;
    if (memcmp(&shadow[addr], data, len) == 0) return;   // nothing changed
    memcpy(&shadow[addr], data, len);
    save();
}
