#include "mood.h"
#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "globals.h"

static Preferences prefs;

// ------------------------------------------------------------
// MOOD LOG
// ------------------------------------------------------------

void saveMoodEntry(int moodIndex)
{

  prefs.begin("moodlog", false);

  unsigned long count = prefs.getULong("count", 0);

  int slot = count % MAX_MOOD_ENTRIES;

  // Save mood
  String moodKey = "mi" + String(slot);
  prefs.putInt(moodKey.c_str(), moodIndex);

  // Save REAL Unix timestamp
  time_t now = time(nullptr);

  String timeKey = "mt" + String(slot);
  prefs.putLong(timeKey.c_str(), (long)now);

  prefs.putULong("count", count + 1);

  prefs.end();

  Serial.println("---- MOOD SAVED ----");
  Serial.print("Mood: ");
  Serial.println(moodNames[moodIndex]);

  struct tm timeinfo;

  if (localtime_r(&now, &timeinfo))
  {

    Serial.printf(
        "Date: %02d/%02d/%04d\n",
        timeinfo.tm_mday,
        timeinfo.tm_mon + 1,
        timeinfo.tm_year + 1900);

    Serial.printf(
        "Time: %02d:%02d:%02d\n",
        timeinfo.tm_hour,
        timeinfo.tm_min,
        timeinfo.tm_sec);
  }

  Serial.println("--------------------");
}

int getMoodLogCount()
{

  prefs.begin("moodlog", true);

  unsigned long count = prefs.getULong("count", 0);

  prefs.end();

  if (count > MAX_MOOD_ENTRIES)
  {
    return MAX_MOOD_ENTRIES;
  }

  return (int)count;
}

void getMoodLogEntry(
    int i,
    String &moodOut,
    String &responseOut,
    unsigned long &timeOut)
{

  moodOut = "";
  responseOut = "";
  timeOut = 0;

  prefs.begin("moodlog", true);

  unsigned long count = prefs.getULong("count", 0);

  if (count == 0 || i < 0 || i >= MAX_MOOD_ENTRIES)
  {
    prefs.end();
    return;
  }

  unsigned long available =
      min(count, (unsigned long)MAX_MOOD_ENTRIES);

  if ((unsigned long)i >= available)
  {
    prefs.end();
    return;
  }

  // Newest entry is count - 1.
  unsigned long absoluteIndex =
      count - 1 - (unsigned long)i;

  int slot =
      absoluteIndex % MAX_MOOD_ENTRIES;

  String moodKey = "mi" + String(slot);

  int moodIndex =
      prefs.getInt(moodKey.c_str(), 0);

  if (moodIndex < 0 || moodIndex >= MOOD_COUNT)
  {
    moodIndex = 0;
  }

  // Read REAL Unix timestamp
  String timeKey = "mt" + String(slot);

  long storedTime =
      prefs.getLong(timeKey.c_str(), 0);

  prefs.end();

  moodOut = String(moodNames[moodIndex]);
  responseOut = String(moodResponses[moodIndex]);

  if (storedTime > 0)
  {
    timeOut = (unsigned long)storedTime;
  }
  else
  {
    timeOut = 0;
  }
}

int loadMoodLog(MoodRecord *out, int maxN)
{
  prefs.begin("moodlog", true);
  unsigned long count = prefs.getULong("count", 0);
  int available = (int)min(count, (unsigned long)MAX_MOOD_ENTRIES);
  if (available > maxN)
    available = maxN;

  for (int i = 0; i < available; i++)
  {
    int slot = (int)((count - 1 - (unsigned long)i) % MAX_MOOD_ENTRIES);
    int m = prefs.getInt(("mi" + String(slot)).c_str(), 0);
    long t = prefs.getLong(("mt" + String(slot)).c_str(), 0);
    out[i].mood = (m >= 0 && m < MOOD_COUNT) ? (uint8_t)m : 0;
    out[i].ts = (t > 0) ? (uint32_t)t : 0;
  }
  prefs.end();
  return available;
}

String formatMoodDate(unsigned long timestamp)
{

  if (timestamp == 0)
  {
    return "--/--/----";
  }

  time_t rawTime = (time_t)timestamp;

  struct tm timeinfo;

  if (!localtime_r(&rawTime, &timeinfo))
  {
    return "--/--/----";
  }

  char buffer[16];

  snprintf(
      buffer,
      sizeof(buffer),
      "%02d/%02d/%04d",
      timeinfo.tm_mday,
      timeinfo.tm_mon + 1,
      timeinfo.tm_year + 1900);

  return String(buffer);
}

String formatMoodTime(unsigned long timestamp)
{

  if (timestamp == 0)
  {
    return "--:--";
  }

  time_t rawTime = (time_t)timestamp;

  struct tm timeinfo;

  if (!localtime_r(&rawTime, &timeinfo))
  {
    return "--:--";
  }

  char buffer[8];

  snprintf(
      buffer,
      sizeof(buffer),
      "%02d:%02d",
      timeinfo.tm_hour,
      timeinfo.tm_min);

  return String(buffer);
}
