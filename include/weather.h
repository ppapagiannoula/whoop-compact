#pragma once

#include <Arduino.h>
#include "display.h"

// Parses Open-Meteo for Athens.
bool fetchWeatherData();

// Boot: restore the last good reading so the screen isn't blank offline.
void weatherLoadCache();

// UI side: marks "loading" and asks the net task to fetch.
void requestWeatherFetch();

//if there's no data, the last try failed, the data came from the NVS
// cache, or it is older than 10 minutes.
bool weatherNeedsRefresh();

// drawWeatherScreen() is declared in display.h (default argument lives there).

// Call from loop(): animates the icon while the Weather screen is showing.
void weatherAnimTick();
