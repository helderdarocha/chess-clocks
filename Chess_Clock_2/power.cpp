#include <Arduino.h>
#include <Wire.h>
#if defined(ARDUINO_ARCH_ESP32)
  #include <esp_sleep.h>
  #include <driver/gpio.h>
#elif defined(ARDUINO_ARCH_SAMD)
  #include <ArduinoLowPower.h>
#else
  #include <avr/sleep.h>
  #include <avr/power.h>
#endif
#include "power.h"
#include "config.h"    // DISPLAY_OFF, DISPLAY_ON, display addresses, pins
#include "display.h"   // showPresetSelect(), showPausedDisplays()

// The five inputs that can wake the clock.
static const uint8_t wakePins[] = { PLY1, PLY2, PAUSE_BTN, PLUS_BTN, MINUS_BTN };

/* ---------- HT16K33 standby ----------
 * Blanking the displays (brightness 0 + clear) still leaves each HT16K33's
 * internal oscillator running. The "system setup" command turns it off
 * (0x20 = standby) or on (0x21 = normal). After waking, the display-on
 * command (0x81: display on, no blink) is sent again, as Adafruit's
 * begin() does. Brightness and display data are restored by the caller.
 */
static void ht16k33Command(uint8_t addr, uint8_t cmd) {
  Wire.beginTransmission(addr);
  Wire.write(cmd);
  Wire.endTransmission();
}

void displaysStandby() {
  ht16k33Command(DISPLAY_ADDRESS_1, 0x20);
  ht16k33Command(DISPLAY_ADDRESS_2, 0x20);
}

void displaysWake() {
  ht16k33Command(DISPLAY_ADDRESS_1, 0x21);   // oscillator on
  ht16k33Command(DISPLAY_ADDRESS_2, 0x21);
  ht16k33Command(DISPLAY_ADDRESS_1, 0x81);   // display on, blink off
  ht16k33Command(DISPLAY_ADDRESS_2, 0x81);
}

#if defined(ARDUINO_ARCH_SAMD)
// Empty handler: the interrupt only needs to wake the CPU.
static void wakeIsr() {}
#endif

// Tries to reduce battery use by turning off everything that is possible.
// The AVR part is mostly boilerplate from the Arduino forum, with some modifications to
// work with the Adafruit 7-segment displays.
// See https://forum.arduino.cc/t/what-to-turn-off-and-how/79151/9
void goToSleep(Adafruit_7segment &d1, Adafruit_7segment &d2,
               bool &sleeping, bool &justWokeUp, unsigned long &lastActivityMs,
               bool showingPresetSelect,
               uint8_t presetIndex, unsigned long presetMs,
               unsigned long time1, unsigned long time2) {

  // Blank both displays, then put their controllers in standby
  d1.setBrightness(DISPLAY_OFF); d1.clear(); d1.writeDisplay();
  d2.setBrightness(DISPLAY_OFF); d2.clear(); d2.writeDisplay();
  displaysStandby();

  // Also turn off the PAUSE LED. loop() normally drives this LED from
  // isPaused(), but loop() is about to block until a button wakes the
  // CPU, so that logic won't run again until after wake —
  // it has to be turned off here instead, even if we were PAUSED.
  digitalWrite(LED_PAUSE, LOW);
  noTone(BUZZER);

  sleeping = true;

#if defined(ARDUINO_ARCH_ESP32)
  // ESP32: light sleep. RAM and all variables are kept and execution
  // continues right here after waking, just like SLEEP_MODE_PWR_DOWN on
  // the AVR, so the rest of the program doesn't change.
  //
  // ESP32 GPIO wake-up is by LEVEL, not by change. The seesaw always holds
  // one lever pin LOW, so "wake on LOW" would wake immediately. Instead
  // each pin is armed to wake on the opposite of its current level: an
  // idle button (HIGH) wakes on LOW, the pressed lever wakes when released.
  for (uint8_t pin : wakePins) {
    gpio_num_t g = (gpio_num_t)digitalPinToGPIONumber(pin);
    gpio_sleep_set_direction(g, GPIO_MODE_INPUT);      // keep the pull-ups
    gpio_sleep_set_pull_mode(g, GPIO_PULLUP_ONLY);     // during sleep
    gpio_wakeup_enable(g, digitalRead(pin) ? GPIO_INTR_LOW_LEVEL : GPIO_INTR_HIGH_LEVEL);
  }
  esp_sleep_enable_gpio_wakeup();

  esp_light_sleep_start();  // halts here until a button/lever changes

  // --- wake up here after any button press ---
  for (uint8_t pin : wakePins)
    gpio_wakeup_disable((gpio_num_t)digitalPinToGPIONumber(pin));
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);

#elif defined(ARDUINO_ARCH_SAMD)
  // SAMD21: standby mode. RAM is kept and execution continues here after
  // waking; millis() stops while asleep, as on the AVR. Wake on CHANGE
  // works in standby because ArduinoLowPower clocks the interrupt
  // controller from the low-power 32 kHz oscillator, so the seesaw's
  // permanently-LOW lever is not a problem. Each pin is on its own
  // interrupt line (see config.h).
  for (uint8_t pin : wakePins)
    LowPower.attachInterruptWakeup(pin, wakeIsr, CHANGE);

  LowPower.deepSleep();     // halts here until a button/lever changes

  // --- wake up here after any button press ---
  for (uint8_t pin : wakePins) {
    detachInterrupt(digitalPinToInterrupt(pin));
    pinMode(pin, INPUT_PULLUP);   // give the pin back to normal digital input
  }

#else
  // Enable pin-change interrupts on all five buttons so any one wakes the CPU.
  // PLY1=4(PD4) PLY2=5(PD5) PAUSE=8(PB0) PLUS=12(PB4) MINUS=15(PC1)
  PCICR  |= _BV(PCIE0);   // enable PCINT[7:0]  (port B — PAUSE, PLUS)
  PCICR  |= _BV(PCIE1);   // enable PCINT[14:8] (port C — MINUS)
  PCICR  |= _BV(PCIE2);   // enable PCINT[23:16](port D — PLY1, PLY2)
  PCMSK0 |= _BV(PCINT0) | _BV(PCINT4);   // PB0=PAUSE, PB4=PLUS
  PCMSK1 |= _BV(PCINT9);                 // PC1=MINUS
  PCMSK2 |= _BV(PCINT20) | _BV(PCINT21); // PD4=PLY1, PD5=PLY2

  power_adc_disable();   // saves ~0.3mA
  power_spi_disable();   // not sure about this, but disabling it anyway
  power_usart0_disable(); // not sure about this, but disabling it anyway

  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  sleep_cpu();              // halts here until interrupt fires

  // --- wake up here after any button press ---
  sleep_disable();

  // Disable pin-change interrupts again
  PCICR  &= ~(_BV(PCIE0) | _BV(PCIE1) | _BV(PCIE2));

  power_adc_enable(); // enable after waking up
  power_spi_enable();
  power_usart0_enable();
#endif

  // Restore displays
  displaysWake();
  d1.setBrightness(DISPLAY_ON);
  d2.setBrightness(DISPLAY_ON);
  sleeping = false;
  justWokeUp = true;
  lastActivityMs = millis();

  // Redraw whatever was showing before sleep
  if (showingPresetSelect) {
    showPresetSelect(presetIndex, presetMs, d1, d2);
  } else {
    showPausedDisplays(d1, time1, d2, time2);
  }
}

#if defined(ARDUINO_ARCH_AVR)
// Empty ISRs needed to wake the CPU
ISR(PCINT0_vect) {}
ISR(PCINT1_vect) {}
ISR(PCINT2_vect) {}
#endif
