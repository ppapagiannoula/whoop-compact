#include "steps.h"
#include <Preferences.h>
#include <math.h>
#include "globals.h"
#include "imu.h"
#include "wifitime.h"

static constexpr float STEP_PEAK_THRESHOLD = 2200.0f;
static constexpr float STEP_RELEASE_THRESHOLD = 800.0f;
static constexpr unsigned long STEP_REFRACTORY_MS = 300;

static portMUX_TYPE activityMux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t stepCount = 0;
static int storedDayKey = 0;
static float magnitudeBaseline = 0;
static bool magnitudeReady = false;
static bool stepArmed = true;
static unsigned long lastStepAt = 0;
static uint32_t lastSavedStepCount = 0;

static int currentDayKey()
{
    if (!wifiTimeSynced || year < 2020 || month < 1 || month > 12 || day < 1 || day > 31)
        return 0;
    return year * 10000 + month * 100 + day;
}

static void saveActivity()
{
    Preferences prefs;
    prefs.begin("activity", false);
    prefs.putUInt("steps", stepCount);
    prefs.putInt("day", storedDayKey);
    prefs.end();
    lastSavedStepCount = stepCount;
}

static void refreshDailyActivity()
{
    int dayKey = currentDayKey();
    if (dayKey == 0 || dayKey == storedDayKey)
        return;

    bool changed = false;
    portENTER_CRITICAL(&activityMux);
    if (storedDayKey != dayKey)
    {
        storedDayKey = dayKey;
        stepCount = 0;
        changed = true;
    }
    portEXIT_CRITICAL(&activityMux);

    if (changed)
        saveActivity();
}

void stepsInit()
{
    Preferences prefs;
    prefs.begin("activity", true);
    stepCount = prefs.getUInt("steps", 0);
    storedDayKey = prefs.getInt("day", 0);
    prefs.end();

    lastSavedStepCount = stepCount;
    refreshDailyActivity();
}

void updateStepCounter()
{
    refreshDailyActivity();

    int16_t ax, ay, az;
    if (!readAccel(ax, ay, az))
        return;

    float magnitude = sqrtf((float)ax * ax + (float)ay * ay + (float)az * az);
    if (!magnitudeReady)
    {
        magnitudeBaseline = magnitude;
        magnitudeReady = true;
        return;
    }

    float deviation = fabsf(magnitude - magnitudeBaseline);
    magnitudeBaseline += (magnitude - magnitudeBaseline) * 0.015f;

    bool save = false;
    unsigned long now = millis();
    portENTER_CRITICAL(&activityMux);
    if (!stepArmed && deviation < STEP_RELEASE_THRESHOLD)
        stepArmed = true;
    if (stepArmed && deviation > STEP_PEAK_THRESHOLD && now - lastStepAt >= STEP_REFRACTORY_MS)
    {
        stepCount++;
        lastStepAt = now;
        stepArmed = false;
        save = stepCount - lastSavedStepCount >= 10;
    }
    portEXIT_CRITICAL(&activityMux);

    if (save)
        saveActivity();
}

uint32_t getStepCount()
{
    refreshDailyActivity();
    portENTER_CRITICAL(&activityMux);
    uint32_t count = stepCount;
    portEXIT_CRITICAL(&activityMux);
    return count;
}