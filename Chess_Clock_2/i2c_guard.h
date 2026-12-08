/* ================================================================
 * i2c_guard.h — Keeps a glitched I2C bus from freezing the clock
 *
 * On the AVR, the Wire library waits forever by default if a transfer
 * goes wrong (noise on SDA/SCL, a device holding SDA low). The clock
 * then freezes until it is power-cycled. This module:
 *   1. frees a stuck bus at startup (all boards),
 *   2. sets a Wire timeout so a bad transfer fails instead of hanging
 *      (AVR; the ESP32 Wire library already has one),
 *   3. after a timeout, frees the bus again and reports it, so loop()
 *      can resend the displays and beep (I2C_GLITCH_BEEP in config.h).
 *
 * Game time is unaffected: it is counted with millis(), not over I2C.
 * ================================================================ */
#pragma once

#include <Arduino.h>

// Use instead of Wire.begin() in setup().
void i2cBegin();

// Call once per loop(). Returns true if an I2C transfer timed out since
// the last call (the bus has already been recovered); the caller should
// then resend the display contents. Always false on boards without a
// Wire timeout flag.
bool i2cCheckAndRecover();
