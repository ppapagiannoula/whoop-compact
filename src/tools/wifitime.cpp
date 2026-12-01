#include "wifitime.h"
#include <WiFi.h>
#include <time.h>
#include "config.h"
#include "globals.h"

bool wifiTimeSynced = false;
static unsigned long lastSyncMillis = 0;

bool syncTimeFromNtp()
{
  configTzTime(TZ_ATHENS, NTP_SERVER);

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 8000))
    return false;

  wifiTimeSynced = true;
  lastSyncMillis = millis();
  hh = timeinfo.tm_hour;
  mm = timeinfo.tm_min;
  ss = timeinfo.tm_sec;
  day = timeinfo.tm_mday;
  month = timeinfo.tm_mon + 1;
  year = timeinfo.tm_year + 1900;
  return true;
}

unsigned long timeSinceLastSyncMs()
{
  if (!wifiTimeSynced)
    return 0xFFFFFFFFUL;
  return millis() - lastSyncMillis;
}

void updateClockFromRTC()
{
  if (wifiTimeSynced)
  {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    hh = timeinfo.tm_hour;
    mm = timeinfo.tm_min;
    ss = timeinfo.tm_sec;
    day = timeinfo.tm_mday;
    month = timeinfo.tm_mon + 1;
    year = timeinfo.tm_year + 1900;
  }
  else
  {
    ss++;
    if (ss >= 60)
    {
      ss = 0;
      mm++;
    }
    if (mm >= 60)
    {
      mm = 0;
      hh++;
    }
    if (hh >= 24)
      hh = 0;
  }
}
