#pragma once

#include <Arduino.h>

void saveMoodEntry(int moodIndex);

int getMoodLogCount();

void getMoodLogEntry(
  int i,
  String &moodOut,
  String &responseOut,
  unsigned long &timeOut
);

// Whole log in one NVS open, newest first. Returns how many records were filled.
struct MoodRecord
{
  uint8_t mood;     // index into moodNames
  uint32_t ts;      // unix time, 0 = unknown (clock was not synced when logged)
};
int loadMoodLog(MoodRecord *out, int maxN);

// Real date/time formatting
String formatMoodDate(unsigned long timestamp);
String formatMoodTime(unsigned long timestamp);