#include <Arduino.h>
#include <Wire.h>
#include "i2c_guard.h"

// How long one I2C transfer may take before it is abandoned (AVR).
// A full display update takes well under 1 ms at 100 kHz.
#define I2C_TIMEOUT_US 3000UL

/*
 * Standard I2C bus recovery. If a device was interrupted in the middle of
 * sending a byte, it can keep holding SDA low and the controller can never
 * start a new transfer. Clocking SCL up to 9 times lets the device finish
 * its byte and release SDA; a STOP condition then resets every device's
 * bus logic. Lines are driven open-drain style: "low" = output LOW,
 * "high" = released (input; the display boards' pull-ups pull it high).
 * Must run while the Wire peripheral is not using the pins.
 */
static void busRecover() {
    pinMode(SDA, INPUT_PULLUP);
    pinMode(SCL, INPUT_PULLUP);
    delayMicroseconds(10);

    for (int i = 0; i < 9 && digitalRead(SDA) == LOW; i++) {
        pinMode(SCL, OUTPUT); digitalWrite(SCL, LOW);   // SCL low
        delayMicroseconds(10);
        pinMode(SCL, INPUT_PULLUP);                     // SCL released
        delayMicroseconds(10);
    }

    // STOP condition: SDA goes low -> high while SCL is high
    pinMode(SDA, OUTPUT); digitalWrite(SDA, LOW);
    delayMicroseconds(10);
    pinMode(SCL, INPUT_PULLUP);
    delayMicroseconds(10);
    pinMode(SDA, INPUT_PULLUP);
    delayMicroseconds(10);
}

static void wireStart() {
    Wire.begin();
#if defined(ARDUINO_ARCH_AVR)
    // Needs Arduino AVR core 1.8.3 or later (PlatformIO and current IDEs have it).
    Wire.setWireTimeout(I2C_TIMEOUT_US, true);  // true = also reset the I2C hardware on timeout
#endif
    // ESP32: Wire already times out (50 ms by default).
    // SAMD21: no timeout API in the core; startup recovery still applies.
}

void i2cBegin() {
    busRecover();   // in case a device was left holding SDA (e.g. reset mid-transfer)
    wireStart();
}

bool i2cCheckAndRecover() {
#if defined(ARDUINO_ARCH_AVR)
    if (!Wire.getWireTimeoutFlag())
        return false;
    // A transfer was abandoned. Free the bus in case a device is still
    // holding SDA, then restart Wire with the same settings.
    Wire.end();
    busRecover();
    wireStart();     // setWireTimeout() also clears the timeout flag
    Wire.clearWireTimeoutFlag();
    return true;
#else
    return false;
#endif
}
