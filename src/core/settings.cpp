#include "settings.h"
#include <Preferences.h>
#include "config.h"
#include "globals.h"

static Preferences prefs;

// ---- Backlight PWM ----
static const int BL_LEDC_CHANNEL = 0;
static const int BL_LEDC_FREQ = 5000;
static const int BL_LEDC_RES_BITS = 8;
static int cachedScreenTimeoutMinutes = -1;
static int activeBrightness = 100;

static void applyTheme(int theme)
{
    switch (theme)
    {
    case THEME_MATRIX:
        COL_BG = MATRIX_COL_BG;
        COL_TEXT = MATRIX_COL_TEXT;
        COL_CHROME = MATRIX_COL_CHROME;
        COL_PINK = MATRIX_COL_PINK;
        COL_PURPLE = MATRIX_COL_PURPLE;
        COL_DIM = MATRIX_COL_DIM;
        break;
    case THEME_CYBERPUNK:
        COL_BG = CYBER_COL_BG;
        COL_TEXT = CYBER_COL_TEXT;
        COL_CHROME = CYBER_COL_CHROME;
        COL_PINK = CYBER_COL_PINK;
        COL_PURPLE = CYBER_COL_PURPLE;
        COL_DIM = CYBER_COL_DIM;
        break;
    default:
        COL_BG = CLASSIC_COL_BG;
        COL_TEXT = CLASSIC_COL_TEXT;
        COL_CHROME = CLASSIC_COL_CHROME;
        COL_PINK = CLASSIC_COL_PINK;
        COL_PURPLE = CLASSIC_COL_PURPLE;
        COL_DIM = CLASSIC_COL_DIM;
        break;
    }
}

static void applyBrightnessPWM(int percent)
{
    int duty = map(percent, 0, 100, 0, 255);
    ledcWrite(BL_LEDC_CHANNEL, duty);
}

void settingsInit()
{
    applyTheme(getDisplayTheme());
    ledcSetup(BL_LEDC_CHANNEL, BL_LEDC_FREQ, BL_LEDC_RES_BITS);
    ledcAttachPin(TFT_BL, BL_LEDC_CHANNEL);
    activeBrightness = getBrightness();
    applyBrightnessPWM(activeBrightness);
}

int getBrightness()
{
    prefs.begin("settings", true);
    int v = prefs.getInt("bright", 100);
    prefs.end();
    if (v < 10)
        v = 10; // never let a stale/bad value leave the screen fully dark
    if (v > 100)
        v = 100;
    return v;
}

void setBrightness(int percent)
{
    if (percent < 10)
        percent = 10;
    if (percent > 100)
        percent = 100;
    prefs.begin("settings", false);
    prefs.putInt("bright", percent);
    prefs.end();
    activeBrightness = percent;
    applyBrightnessPWM(percent);
}

String getUnlockPin()
{
    prefs.begin("settings", true);
    String pin = prefs.getString("pin", "0000");
    prefs.end();
    return pin;
}

void setUnlockPin(const String &pin)
{
    prefs.begin("settings", false);
    prefs.putString("pin", pin);
    prefs.end();
}

int getScreenTimeoutMinutes()
{
    if (cachedScreenTimeoutMinutes >= 0)
        return cachedScreenTimeoutMinutes;

    prefs.begin("settings", true);
    cachedScreenTimeoutMinutes = prefs.getInt("screenoff", 10);
    prefs.end();
    if (cachedScreenTimeoutMinutes < 1)
        cachedScreenTimeoutMinutes = 1;
    if (cachedScreenTimeoutMinutes > 60)
        cachedScreenTimeoutMinutes = 60;
    return cachedScreenTimeoutMinutes;
}

void setScreenTimeoutMinutes(int minutes)
{
    if (minutes < 1)
        minutes = 1;
    if (minutes > 60)
        minutes = 60;
    cachedScreenTimeoutMinutes = minutes;
    screenTimeoutMinutes = minutes;
    prefs.begin("settings", false);
    prefs.putInt("screenoff", minutes);
    prefs.end();
}

void wakeDisplay()
{
    if (!displaySleeping)
        return;
    displaySleeping = false;
    sleepBacklightOff = false;
    applyBrightnessPWM(activeBrightness);
}

void sleepDisplay()
{
    if (displaySleeping)
        return;
    displaySleeping = true;
    sleepStartedMillis = millis();
    sleepBacklightOff = false;
    applyBrightnessPWM(20);
}

void sleepBacklightOffNow()
{
    sleepBacklightOff = true;
    applyBrightnessPWM(0);
}

void setBacklightBrightness(int percent)
{
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;
    applyBrightnessPWM(percent);
}
void factoryResetSettings()
{
    prefs.begin("settings", false);
    prefs.clear();
    prefs.end();

    cachedScreenTimeoutMinutes = 10;
    screenTimeoutMinutes = 10;
    activeBrightness = 100;
    selectedTheme = THEME_CLASSIC;
    applyTheme(THEME_CLASSIC);
    displaySleeping = false;
    applyBrightnessPWM(activeBrightness);
}

int getDisplayTheme()
{
    prefs.begin("settings", true);
    int theme = prefs.getInt("theme", THEME_CLASSIC);
    prefs.end();
    if (theme < THEME_CLASSIC || theme >= THEME_COUNT)
        theme = THEME_CLASSIC;
    return theme;
}

void setDisplayTheme(int theme)
{
    if (theme < THEME_CLASSIC || theme >= THEME_COUNT)
        theme = THEME_CLASSIC;
    prefs.begin("settings", false);
    prefs.putInt("theme", theme);
    prefs.end();
    selectedTheme = theme;
    applyTheme(theme);
}
