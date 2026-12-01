#include "battery.h"
#include "config.h"

// Typical 1-cell LiPo, resting-ish voltage -> percent. Tune for your cell.
struct CurvePoint
{
  int mv;
  int pct;
};
static const CurvePoint CURVE[] = {
    {4200, 100}, {4150, 95}, {4110, 90}, {4080, 85}, {4020, 80},
    {3980, 75}, {3950, 70}, {3910, 65}, {3870, 60}, {3850, 55},
    {3840, 50}, {3820, 45}, {3800, 40}, {3790, 35}, {3770, 30},
    {3750, 25}, {3730, 20}, {3710, 15}, {3690, 10}, {3610, 5},
    {3300, 0}};
static const int CURVE_N = sizeof(CURVE) / sizeof(CURVE[0]);

static float smoothedMv = 0;
static int lastPinMv = 0;
static unsigned long lastSample = 0;
static bool havePercentSample = false;

// Charging heuristic: keep ~1 minute of history (one point per sample).
static const int HISTORY_N = 12;
static float history[HISTORY_N];
static int historyCount = 0;
static bool charging = false;

static int voltageToPercent(int mv)
{
  if (mv >= CURVE[0].mv)
    return 100;
  if (mv <= CURVE[CURVE_N - 1].mv)
    return 0;
  for (int i = 0; i < CURVE_N - 1; i++)
  {
    if (mv <= CURVE[i].mv && mv > CURVE[i + 1].mv)
    {
      float span = CURVE[i].mv - CURVE[i + 1].mv;
      float frac = (mv - CURVE[i + 1].mv) / span;
      return (int)(CURVE[i + 1].pct + frac * (CURVE[i].pct - CURVE[i + 1].pct) + 0.5f);
    }
  }
  return 0;
}

void batteryInit()
{
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_6db);
}

static int readPinMillivolts()
{
  const int N = 16;
  long sum = 0;
  int lo = 100000, hi = 0;
  for (int i = 0; i < N; i++)
  {
    int v = analogReadMilliVolts(BAT_ADC_PIN);
    sum += v;
    if (v < lo)
      lo = v;
    if (v > hi)
      hi = v;
    delayMicroseconds(200);
  }
  return (int)((sum - lo - hi) / (N - 2));
}

void batteryUpdate(bool force)
{
  unsigned long now = millis();
  if (!force)
  {
    if (!HAS_BATTERY)
      return;
    if (havePercentSample && now - lastSample < BAT_SAMPLE_INTERVAL_MS)
      return;
  }
  lastSample = now;

  lastPinMv = readPinMillivolts();
  float mv = lastPinMv * BAT_DIVIDER_RATIO * BAT_CAL_FACTOR;

  if (!havePercentSample)
    smoothedMv = mv;
  else
    smoothedMv += (mv - smoothedMv) * 0.25f; // gentle smoothing, kills ADC jitter
  havePercentSample = true;

  if (historyCount < HISTORY_N)
    history[historyCount++] = smoothedMv;
  else
  {
    for (int i = 0; i < HISTORY_N - 1; i++)
      history[i] = history[i + 1];
    history[HISTORY_N - 1] = smoothedMv;
  }

  if (historyCount >= 4)
  {
    float rise = history[historyCount - 1] - history[0];
    bool atTop = smoothedMv >= 4170;
    if (rise >= 10.0f || (atTop && rise > -5.0f))
      charging = true;
    else if (rise <= -8.0f || (!atTop && rise < 3.0f))
      charging = false;
  }
}

bool isBatteryAvailable()
{
  return HAS_BATTERY != 0;
}

int getBatteryMillivolts()
{
  return havePercentSample ? (int)(smoothedMv + 0.5f) : 0;
}

int getBatteryRawPinMillivolts()
{
  return lastPinMv;
}

int getBatteryPercent()
{
  if (!isBatteryAvailable() || !havePercentSample)
    return -1;
  return voltageToPercent((int)(smoothedMv + 0.5f));
}

bool isBatteryCharging()
{
  return isBatteryAvailable() && charging;
}

bool isBatteryLow()
{
  int p = getBatteryPercent();
  return p >= 0 && p <= BAT_LOW_PERCENT && !charging;
}

bool isBatteryCritical()
{
  int p = getBatteryPercent();
  return p >= 0 && p <= BAT_CRITICAL_PERCENT && !charging;
}
