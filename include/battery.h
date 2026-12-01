#pragma once
#include <Arduino.h>

// Battery monitoring for the Waveshare ESP32-S3-Touch-LCD-1.28:
// battery sense is GPIO1 through a 200k/100k divider (config.h).
//
// Everything is gated by HAS_BATTERY in config.h. While it is 0 the Home
// screen shows "USB POWER" and nothing here pretends to know a percentage.
// The System > Battery screen still shows the raw reading, so you can
// validate the wiring with a multimeter before trusting the percentage.
//
// Accuracy: percent is estimated from voltage with a typical 1-cell LiPo
// curve. That is good to roughly +-10% when discharging, and reads HIGH
// while charging (charger voltage inflates it). For real capacity tracking,
// swap getBatteryPercent() to a fuel-gauge IC such as the MAX17048 (I2C
// 0x36 — doesn't clash with the touch/IMU addresses). This file is the only
// place that would change.

void batteryInit();

// Call from loop(). Samples every BAT_SAMPLE_INTERVAL_MS (or immediately if
// force is true, used by the diagnostic screen).
void batteryUpdate(bool force = false);

bool isBatteryAvailable();       // HAS_BATTERY == 1
int getBatteryMillivolts();      // smoothed battery voltage, mV (0 = no sample yet)
int getBatteryRawPinMillivolts(); // voltage at the ADC pin, before the divider
int getBatteryPercent();         // 0-100, or -1 when not available
bool isBatteryCharging();        // heuristic: voltage rising, or sitting at full
bool isBatteryLow();             // <= BAT_LOW_PERCENT and not charging
bool isBatteryCritical();        // <= BAT_CRITICAL_PERCENT and not charging
