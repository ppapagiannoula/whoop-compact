#pragma once
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
#include <stdlib.h>

// The UI framebuffer. It is a normal TFT_eSprite plus one extra: moveToPsram().
//
// TFT_eSPI allocates sprites with plain calloc(), which on the Arduino ESP32 core only
// ends up in PSRAM under some sdkconfigs (and TFT_eSPI's own PSRAM branch is compiled out
// on this core). So we let TFT_eSPI create the sprite, then move its pixel buffer to PSRAM
// ourselves. Only touches protected members of TFT_eSprite from TFT_eSPI 2.5.43
// (pinned in platformio.ini).
class FrameSprite : public TFT_eSprite
{
public:
  explicit FrameSprite(TFT_eSPI *tft) : TFT_eSprite(tft) {}

  // Returns true when the 16-bit pixel buffer now lives in PSRAM.
  bool moveToPsram()
  {
    if (!_created || _bpp != 16)
      return false;

    // Same size TFT_eSPI's callocSprite() uses for one 16-bit frame: w*h pixels + 1 spare.
    size_t bytes = ((size_t)_iwidth * (size_t)_iheight + 1) * sizeof(uint16_t);
    uint8_t *ps = (uint8_t *)heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (ps == nullptr)
      return false;

    free(_img8_1); // the internal-RAM buffer TFT_eSPI just made
    _img8 = ps;
    _img8_1 = ps;
    _img8_2 = ps;
    _img4 = ps;
    _img = (uint16_t *)ps;
    return true;
  }
};

extern TFT_eSPI tft;
extern FrameSprite sprite;

// ---- Clock ----
extern int hh, mm, ss;
extern int day, month, year;
extern unsigned long lastTick;
extern unsigned long bootTime;

// ---- Screens ----
enum Screen {
  SCREEN_PIN,
  SCREEN_HOME,
  SCREEN_MENU,
  SCREEN_TOOLS,
  SCREEN_TIMER,
  SCREEN_STOPWATCH,
  SCREEN_FLASH,
  SCREEN_SCAN,
  SCREEN_SNAKE,
  SCREEN_WEATHER,
  SCREEN_MOOD,
  SCREEN_MOOD_LOG,
  SCREEN_PHONE,
  SCREEN_NOTIFICATION,
  SCREEN_UPSIDE_DOWN,
  SCREEN_BREATHING,
  SCREEN_MISSIONS,
  SCREEN_SETTINGS
};
extern Screen currentScreen;

extern const char* menuItems[];
extern const int MENU_COUNT;
extern int selectedMenu;

// ---- Touch state ----
extern bool touching;
extern int touchStartX, touchStartY, lastTouchX, lastTouchY;
extern unsigned long touchStartTime;

// ---- Shake state ----
extern float baselineMag;
extern float shakeEnergy;
extern unsigned long shakeOverlayUntil;
extern bool shakeActive;
extern int consecutiveTierHits;
extern unsigned long shakeCooldownUntil;

// ---- Mood state ----
extern const char* moodNames[];
extern const char* moodResponses[];
extern const int MOOD_COUNT;
extern const int CHAOS_INDEX;
extern int selectedMood;

extern bool moodResponseActive;
extern int moodResponseIndex;
extern unsigned long moodResponseStart;
extern unsigned long moodResponseUntil;
extern bool moodResponsePhaseDrawn;

// ---- Mood log navigation ----
extern int moodLogOffset;

// ---- Weather state ----
extern bool weatherReady;
extern bool weatherFetchFailed;
extern bool weatherIsDay;
extern unsigned long weatherLastUpdated;
extern float weatherTemp;
extern float weatherFeelsLike;
extern float weatherLow;
extern float weatherHigh;
extern int weatherCode;
extern String weatherCondition;
extern bool weatherLoading;          // a fetch has been requested and hasn't finished
extern long weatherUpdatedEpoch;     // wall-clock time of the reading (0 = unknown)
extern bool weatherLoadedFromCache;  // data came from NVS, not a fresh fetch

// ---- PIN authentication ----
extern String enteredPin;
extern int pinAttempts;
extern bool pinUnlocked;
extern unsigned long pinLockoutUntil; // 0 = not locked out

// ---- Tools state ----
extern int selectedTool;
extern unsigned long timerDuration;
extern unsigned long timerStartTime;
extern bool timerRunning;
extern bool timerFinished;
extern unsigned long timerAlertUntil;
extern unsigned long stopwatchStartTime;   // millis() when the current run started
extern unsigned long stopwatchElapsedMs;   // time banked from earlier runs (pause/resume)
extern bool stopwatchRunning;
extern int timerPresetIndex;               // index into TIMER_PRESETS_MIN
extern int preFlashBrightness; // brightness saved before FLASH forces 100%, restored on exit

// ---- Spy scanner (radar sweep animation, Tools > Scan) ----
#define SCAN_MAX_BLIPS 5
extern float scanAngle;
extern unsigned long scanBlipTime[SCAN_MAX_BLIPS];
extern int scanBlipX[SCAN_MAX_BLIPS];
extern int scanBlipY[SCAN_MAX_BLIPS];
extern bool scanBlipActive[SCAN_MAX_BLIPS];

// ---- Idle auto-lock ----
extern unsigned long lastActivityMillis;

// ---- Settings menu navigation ----
enum SettingsSubScreen {
  SETTINGS_MENU,
  SETTINGS_PIN_NEW,
  SETTINGS_PIN_CONFIRM,
  SETTINGS_DISPLAY,        // theme + screen timeout + brightness, all on one screen
  SETTINGS_SYSTEM,
  SETTINGS_SYSTEM_INFO,
  SETTINGS_FACTORY_RESET,
  SETTINGS_ABOUT
};
extern SettingsSubScreen settingsSubScreen;
extern const char* settingsItems[];
extern const int SETTINGS_COUNT;
extern int selectedSetting;
extern const char* systemItems[];
extern const int SYSTEM_COUNT;
extern int selectedSystem;

enum DisplayTheme {
  THEME_CLASSIC,
  THEME_MATRIX,
  THEME_CYBERPUNK
};
extern const char* themeNames[];
extern const int THEME_COUNT;
extern int selectedTheme;

extern int screenTimeoutMinutes;

// Display sleep state. A sleeping display wakes on the first touch.
extern bool displaySleeping;
extern unsigned long wakePinDeadline;
extern unsigned long sleepStartedMillis;
extern bool sleepBacklightOff;

extern String pinNewBuffer;
extern String pinEntryBuffer;

extern bool lowBatteryShown;
