#include "display.h"
#include "globals.h"
#include "config.h"
#include "mood.h"
#include <time.h>

static bool breathingAnimationActive = false;
static unsigned long breathingAnimationStartedAt = 0;
static unsigned long lastBreathingFrameAt = 0;

// ============================================================
// MOOD LIST SCREEN
// ============================================================

void drawMoodScreen()
{
  clearScreen();
  drawTopTitle("MOOD");

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.setTextSize(1);
  sprite.drawString("HOW ARE YOU, AGENT?", 120, 74);

  drawSelectableList(moodNames, MOOD_COUNT, selectedMood, MOOD_LIST_START_Y, MOOD_LIST_SPACING);

  sprite.pushSprite(0, 0);
}

// ============================================================
// SAVE ANIMATION — brief pulsing heart, played once right when a mood
// gets logged.
// ============================================================

void drawSaveAnimation()
{
  int sizes[] = {4, 10, 16, 22, 16, 10};
  for (int i = 0; i < 6; i++)
  {
    sprite.fillSprite(COL_BG);
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.setTextSize(1);
    sprite.drawString("LOGGING...", 120, 70);

    drawHeart(120, 120, sizes[i], COL_PINK);

    sprite.pushSprite(0, 0);
    delay(35);
  }
}

// ============================================================
// MOOD RESPONSE (shown briefly after tapping a mood)
// ============================================================

void drawMoodResponse()
{
  clearScreen();
  sprite.setTextDatum(MC_DATUM);

  bool isChaos = (moodResponseIndex == CHAOS_INDEX);
  unsigned long elapsed = millis() - moodResponseStart;

  if (isChaos && elapsed < 1200)
  {
    // Stage 1: alert
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.setTextSize(2);
    sprite.drawString("!! AGENT ALERT !!", 120, 90);

    sprite.setTextSize(1);
    sprite.drawString("CHAOS LEVEL", 120, 120);

    int meterPercent = constrain((int)(elapsed * 100 / 1200), 0, 100);
    int barW = 160, barH = 14;
    int filled = (barW * meterPercent) / 100;
    sprite.drawRect(40, 135, barW, barH, COL_CHROME);
    sprite.fillRect(40, 135, filled, barH, TFT_RED);
  }
  else if (isChaos)
  {
    // Stage 2: reassurance
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.setTextSize(2);
    sprite.drawString("...BUT WE'RE OK", 120, 110);
  }
  else
  {
    // Every other mood: name + response line
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.setTextSize(2);
    sprite.drawString(moodNames[moodResponseIndex], 120, 95);

    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.setTextSize(1);
    sprite.drawString(moodResponses[moodResponseIndex], 120, 125);
  }

  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.setTextSize(1);
  sprite.drawString("LOGGED", 120, 205);

  sprite.pushSprite(0, 0);
}

// What the last breathing frame showed; a new frame is only drawn when it would differ.
static long breathingLastKey = -1;

void startBreathingAnimation()
{
  breathingAnimationActive = true;
  breathingLastKey = -1;
  breathingAnimationStartedAt = millis();
  lastBreathingFrameAt = 0;
  moodResponseActive = false;
  currentScreen = SCREEN_BREATHING;
  updateBreathingAnimation();
}

void finishBreathingAnimation()
{
  if (!breathingAnimationActive)
    return;
  breathingAnimationActive = false;
  currentScreen = SCREEN_MOOD;
  drawMoodScreen();
}

void redrawBreathingAnimation()
{
  breathingLastKey = -1; // force a frame even if nothing changed (screen was covered)
  lastBreathingFrameAt = 0;
  updateBreathingAnimation();
}

void updateBreathingAnimation()
{
  if (!breathingAnimationActive || currentScreen != SCREEN_BREATHING || displaySleeping)
    return;

  unsigned long now = millis();
  unsigned long elapsed = now - breathingAnimationStartedAt;
  if (elapsed >= 19000)
  {
    finishBreathingAnimation();
    return;
  }
  if (now - lastBreathingFrameAt < 80)
    return;
  lastBreathingFrameAt = now;

  const char *phase;
  unsigned long phaseElapsed;
  unsigned long phaseDuration;
  int radius;
  if (elapsed < 4000)
  {
    phase = "INHALE";
    phaseElapsed = elapsed;
    phaseDuration = 4000;
    radius = 20 + (int)(38 * phaseElapsed / phaseDuration);
  }
  else if (elapsed < 11000)
  {
    phase = "HOLD";
    phaseElapsed = elapsed - 4000;
    phaseDuration = 7000;
    radius = 58;
  }
  else
  {
    phase = "EXHALE";
    phaseElapsed = elapsed - 11000;
    phaseDuration = 8000;
    radius = 58 - (int)(38 * phaseElapsed / phaseDuration);
  }

  int secondsLeft = (int)((phaseDuration - phaseElapsed + 999) / 1000);
  long key = (long)radius * 1000 + secondsLeft * 10 + (phase[0] == 'I' ? 1 : (phase[0] == 'H' ? 2 : 3));
  if (key == breathingLastKey)
    return; // identical to what is already on screen
  breathingLastKey = key;

  static uint32_t bandToken = 0;
  bool wiped = clearScreen();
  drawTopTitle("BREATHE, AGENT");
  sprite.drawCircle(120, 127, radius, COL_PINK);
  sprite.drawCircle(120, 127, radius - 5, COL_CHROME);
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextColor(COL_TEXT, COL_BG);
  sprite.setTextSize(1);
  sprite.drawString(phase, 120, 122);
  sprite.drawString(String(secondsLeft), 120, 139);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.drawString("TAP TO SKIP", 120, 205);

  // Only the circle and the phase/countdown text move; title and "TAP TO SKIP" don't.
  if (bandPushAllowed(bandToken, wiped))
    pushSpriteRows(BREATH_BAND_Y0, BREATH_BAND_Y1);
  else
    sprite.pushSprite(0, 0);
}

// ============================================================
// MOOD LOG SCREEN — three swipeable views instead of a list:
//   0 WEEK  : mood line over the last 7 days (tap a day for its entries)
//   1 MIX   : what you feel most, bars + streak
//   2 RING  : a 24h clock, one ring per day, a dot per log (when do you feel what)
// Swipe up/down = next/previous view, swipe right = back, same as before.
// ============================================================

static const int LOG_PAGES = 3;
static int logPage = 0;
static int logSelDay = 0; // days ago (0 = today) highlighted on the WEEK view

// How good each mood is, indexed like moodNames: HAPPY CALM TIRED STRESSED MEH CHAOS
static const int8_t MOOD_VALENCE[] = {5, 4, 2, 1, 3, 0};

static int valenceOf(uint8_t mood) { return mood < 6 ? MOOD_VALENCE[mood] : 3; }

static uint16_t valenceColor(int v)
{
  if (v >= 4)
    return COL_PINK;
  if (v == 3)
    return COL_CHROME;
  if (v == 2)
    return COL_PURPLE;
  return TFT_RED;
}

static int daysFromCivil(int y, int m, int d)
{
  y -= (m <= 2);
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static bool localParts(uint32_t ts, int &dayNum, int &hour, int &minute)
{
  if (ts < 1700000000UL) // clock was not synced when this was logged
    return false;
  time_t t = (time_t)ts;
  struct tm tmv;
  if (!localtime_r(&t, &tmv))
    return false;
  dayNum = daysFromCivil(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
  hour = tmv.tm_hour;
  minute = tmv.tm_min;
  return true;
}

struct LogEntryView
{
  uint8_t mood;
  int8_t ago;   // days ago, -1 = unknown date
  int16_t mins; // minutes since midnight
};

struct LogStats
{
  int n;                     // all entries
  int nDated;                // entries with a usable date
  int todayNum;              // day number of "today" (or of the newest entry if the clock is off)
  LogEntryView e[MAX_MOOD_ENTRIES]; // newest first
  int perMood[6];
  int streak;
};

static void analyseLog(LogStats &st)
{
  static MoodRecord rec[MAX_MOOD_ENTRIES];
  st.n = loadMoodLog(rec, MAX_MOOD_ENTRIES);
  st.nDated = 0;
  st.streak = 0;
  for (int i = 0; i < 6; i++)
    st.perMood[i] = 0;

  int dn, hr, mn;
  time_t now = time(nullptr);
  st.todayNum = 0;
  if (localParts((uint32_t)now, dn, hr, mn))
    st.todayNum = dn;
  else
    for (int i = 0; i < st.n && st.todayNum == 0; i++)
      if (localParts(rec[i].ts, dn, hr, mn))
        st.todayNum = dn;

  bool seen[64] = {false};
  for (int i = 0; i < st.n; i++)
  {
    st.e[i].mood = rec[i].mood;
    st.e[i].ago = -1;
    st.e[i].mins = 0;
    if (rec[i].mood < 6)
      st.perMood[rec[i].mood]++;
    if (st.todayNum != 0 && localParts(rec[i].ts, dn, hr, mn))
    {
      int ago = st.todayNum - dn;
      if (ago >= 0 && ago < 120)
      {
        st.e[i].ago = (int8_t)ago;
        st.e[i].mins = (int16_t)(hr * 60 + mn);
        st.nDated++;
        if (ago < 64)
          seen[ago] = true;
      }
    }
  }
  int d = seen[0] ? 0 : 1; // a streak survives until the end of tomorrow
  while (d < 64 && seen[d])
  {
    st.streak++;
    d++;
  }
}

static void drawPageDots(int page)
{
  for (int i = 0; i < LOG_PAGES; i++)
  {
    int x = 120 + (i - 1) * 12;
    if (i == page)
      sprite.fillCircle(x, 224, 3, COL_PINK);
    else
      sprite.drawCircle(x, 224, 2, COL_DIM);
  }
}

static const char *WEEKDAY_SHORT[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

static int weekdayOf(int dayNum) { return ((dayNum % 7) + 11) % 7; } // 1970-01-01 was a Thursday

// ---- page 0: WEEK ----
static void drawLogWeek(const LogStats &st)
{
  drawTopTitle("MOOD LOG");
  const int x0 = 54, dx = 22;
  auto yOf = [](float v) { return 138 - (int)(v * 11.0f); };

  sprite.setTextDatum(MR_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_DIM, COL_BG);
  const int gridV[] = {5, 3, 0};
  const char *gridName[] = {"HAPPY", "MEH", "CHAOS"};
  for (int g = 0; g < 3; g++)
  {
    for (int x = x0 - 6; x <= x0 + 6 * dx + 6; x += 6)
      sprite.drawPixel(x, yOf(gridV[g]), COL_DIM);
    sprite.drawString(gridName[g], x0 - 12, yOf(gridV[g]));
  }

  int sumV[7] = {0}, cnt[7] = {0};
  for (int i = 0; i < st.n; i++)
    if (st.e[i].ago >= 0 && st.e[i].ago < 7)
    {
      sumV[st.e[i].ago] += valenceOf(st.e[i].mood);
      cnt[st.e[i].ago]++;
    }

  // line first, dots on top
  int px = -1, py = 0;
  for (int c = 0; c < 7; c++)
  {
    int ago = 6 - c;
    if (cnt[ago] == 0)
    {
      px = -1;
      continue;
    }
    int x = x0 + c * dx, y = yOf((float)sumV[ago] / cnt[ago]);
    if (px >= 0)
      sprite.drawLine(px, py, x, y, COL_CHROME);
    px = x;
    py = y;
  }

  sprite.setTextDatum(MC_DATUM);
  for (int c = 0; c < 7; c++)
  {
    int ago = 6 - c;
    int x = x0 + c * dx;
    if (cnt[ago] > 0)
    {
      float avg = (float)sumV[ago] / cnt[ago];
      sprite.fillCircle(x, yOf(avg), 4, valenceColor((int)(avg + 0.5f)));
      if (cnt[ago] > 1)
        sprite.drawCircle(x, yOf(avg), 7, COL_DIM); // several logs that day
    }
    else
      sprite.fillCircle(x, yOf(2.5f), 1, COL_DIM);

    if (ago == logSelDay)
      sprite.drawRoundRect(x - 10, 70, 20, 98, 6, COL_PINK);
    char letter[2] = {WEEKDAY_SHORT[weekdayOf(st.todayNum - ago)][0], 0};
    sprite.setTextColor(ago == logSelDay ? COL_PINK : COL_DIM, COL_BG);
    sprite.drawString(letter, x, 158);
  }

  // selected day
  char head[32];
  int lastIdx = -1, dayCount = 0;
  for (int i = 0; i < st.n; i++)
    if (st.e[i].ago == logSelDay)
    {
      if (lastIdx < 0)
        lastIdx = i; // newest first, so the first hit is the latest
      dayCount++;
    }
  snprintf(head, sizeof(head), "%s  %d LOG%s", logSelDay == 0 ? "TODAY" : WEEKDAY_SHORT[weekdayOf(st.todayNum - logSelDay)],
           dayCount, dayCount == 1 ? "" : "S");
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString(head, 120, 177);
  if (lastIdx >= 0)
  {
    char last[32];
    snprintf(last, sizeof(last), "%s %02d:%02d", moodNames[st.e[lastIdx].mood], st.e[lastIdx].mins / 60, st.e[lastIdx].mins % 60);
    sprite.setTextColor(valenceColor(valenceOf(st.e[lastIdx].mood)), COL_BG);
    sprite.drawString(last, 120, 192);
  }
  else
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("NOTHING LOGGED", 120, 192);
  }
  drawPageDots(0);
}

// ---- page 1: MIX ----
static void drawLogMix(const LogStats &st)
{
  drawTopTitle("MOOD MIX");
  int order[6] = {0, 1, 2, 3, 4, 5};
  for (int i = 1; i < 6; i++) // tiny insertion sort, most frequent first
    for (int j = i; j > 0 && st.perMood[order[j]] > st.perMood[order[j - 1]]; j--)
    {
      int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  int mx = max(1, st.perMood[order[0]]);

  sprite.setTextSize(1);
  for (int r = 0; r < 6; r++)
  {
    int m = order[r], y = 78 + r * 14;
    sprite.setTextDatum(ML_DATUM);
    sprite.setTextColor(st.perMood[m] ? COL_CHROME : COL_DIM, COL_BG);
    sprite.drawString(moodNames[m], 38, y);
    int w = (st.perMood[m] * 84) / mx;
    if (st.perMood[m] > 0)
      sprite.fillRoundRect(92, y - 4, max(w, 3), 8, 3, valenceColor(valenceOf(m)));
    else
      sprite.drawFastHLine(92, y, 4, COL_DIM);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(String(st.perMood[m]), 92 + max(w, 3) + 5, y);
  }

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextColor(COL_PINK, COL_BG);
  String headline = "MOSTLY " + String(moodNames[order[0]]);
  sprite.drawString(headline, 120, 176);
  sprite.setTextColor(COL_CHROME, COL_BG);
  if (st.streak >= 2)
    sprite.drawString("STREAK " + String(st.streak) + " DAYS", 120, 192);
  else
    sprite.drawString(String(st.n) + " LOGS", 120, 192);
  drawPageDots(1);
}

// ---- page 2: RING (24h clock, one ring per day) ----
static void drawLogRing(const LogStats &st)
{
  const int cx = 120, cy = 118;
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.drawString("00", cx, cy - 92);
  sprite.drawString("06", cx + 92, cy);
  sprite.drawString("12", cx, cy + 92);
  sprite.drawString("18", cx - 92, cy);
  for (int d = 0; d < 7; d++)
    sprite.drawCircle(cx, cy, 78 - d * 7, COL_DIM);
  // quarter marks
  sprite.drawFastHLine(cx - 82, cy, 8, COL_CHROME);
  sprite.drawFastHLine(cx + 74, cy, 8, COL_CHROME);
  sprite.drawFastVLine(cx, cy - 82, 8, COL_CHROME);
  sprite.drawFastVLine(cx, cy + 74, 8, COL_CHROME);

  int sumV[4] = {0}, cnt[4] = {0}; // night, morning, afternoon, evening
  for (int i = 0; i < st.n; i++)
  {
    if (st.e[i].ago < 0 || st.e[i].ago > 6)
      continue;
    float a = (st.e[i].mins / 1440.0f) * 2.0f * PI - PI / 2.0f;
    int r = 78 - st.e[i].ago * 7;
    sprite.fillCircle(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), st.e[i].ago == 0 ? 3 : 2,
                      valenceColor(valenceOf(st.e[i].mood)));
    int part = st.e[i].mins / 360;
    sumV[part] += valenceOf(st.e[i].mood);
    cnt[part]++;
  }

  static const char *partName[] = {"NIGHT", "MORN", "AFTN", "EVE"};
  int best = -1;
  float bestAvg = -1;
  for (int p = 0; p < 4; p++)
    if (cnt[p] > 0 && (float)sumV[p] / cnt[p] > bestAvg)
    {
      bestAvg = (float)sumV[p] / cnt[p];
      best = p;
    }
  if (best >= 0)
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("BEST", cx, cy - 8);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(partName[best], cx, cy + 6);
  }
  else
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("7 DAYS", cx, cy);
  }
  drawPageDots(2);
}

void drawMoodLogScreen()
{
  clearScreen();

  static LogStats st; // ~0.4 KB per call on the stack otherwise; keep it in static RAM
  analyseLog(st);

  if (st.n == 0)
  {
    drawTopTitle("MOOD LOG");
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.setTextSize(1);
    sprite.drawString("NO ENTRIES YET", 120, 120);
    sprite.pushSprite(0, 0);
    return;
  }
  if (st.todayNum == 0) // no usable clock anywhere: nothing to chart by day
  {
    drawLogMix(st);
    sprite.pushSprite(0, 0);
    return;
  }

  switch (logPage)
  {
  case 0:
    drawLogWeek(st);
    break;
  case 1:
    drawLogMix(st);
    break;
  default:
    drawLogRing(st);
    break;
  }
  sprite.pushSprite(0, 0);
}

void moodLogOpen()
{
  logPage = 0;
  logSelDay = 0;
  currentScreen = SCREEN_MOOD_LOG;
  drawMoodLogScreen();
}

void moodLogChangePage(int dir)
{
  logPage = (logPage + dir + LOG_PAGES) % LOG_PAGES;
  drawMoodLogScreen();
}

// Tap on the WEEK view picks a day; a tap anywhere else flips to the next view.
void moodLogTap(int x, int y)
{
  if (logPage == 0 && y >= 68 && y <= 170)
  {
    int c = (x - 54 + 11) / 22; // column 0..6, oldest to newest
    if (x >= 43 && c >= 0 && c <= 6)
    {
      logSelDay = 6 - c;
      drawMoodLogScreen();
      return;
    }
  }
  moodLogChangePage(1);
}
