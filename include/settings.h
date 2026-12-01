#pragma once
#include <Arduino.h>

// Centralized, NVS-backed (Preferences) user settings: display
// brightness, unlock PIN, display sleep timeout and theme — all editable from
// Settings (brightness/timeout/theme live together on Settings > Display).
// Wi-Fi networks are NOT stored here any more: they come from secrets.h.
// Call settingsInit() once from setup(), before anything else touches these.

void settingsInit();

// ---- Unlock PIN (4 digits) ----
String getUnlockPin();
void setUnlockPin(const String &pin);

// ---- Display sleep timeout, in minutes (0 = never) ----
int getScreenTimeoutMinutes();
void setScreenTimeoutMinutes(int minutes);
int getBrightness();
void setBrightness(int percent);
void wakeDisplay();
void sleepDisplay();
void sleepBacklightOffNow(); // second sleep stage: backlight fully off (IMU double-tap still wakes)
void setBacklightBrightness(int percent);
void factoryResetSettings();

// ---- Display theme ----
int getDisplayTheme();
void setDisplayTheme(int theme);
