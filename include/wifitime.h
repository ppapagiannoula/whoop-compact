#pragma once
#include <Arduino.h>

extern bool wifiTimeSynced;

// Call from the net task while Wi-Fi is connected. Fetches the real time via
// NTP and updates hh/mm/ss/day/month/year. Returns true on success.
bool syncTimeFromNtp();

unsigned long timeSinceLastSyncMs();

// Call once per second in loop() — refreshes hh/mm/ss/day/month/year.
void updateClockFromRTC();
