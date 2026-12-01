#include "globals.h"
#include "config.h"

uint16_t COL_BG = CLASSIC_COL_BG;
uint16_t COL_TEXT = CLASSIC_COL_TEXT;
uint16_t COL_CHROME = CLASSIC_COL_CHROME;
uint16_t COL_PINK = CLASSIC_COL_PINK;
uint16_t COL_PURPLE = CLASSIC_COL_PURPLE;
uint16_t COL_DIM = CLASSIC_COL_DIM;

TFT_eSPI tft = TFT_eSPI();
FrameSprite sprite(&tft);

int hh = 21;
int mm = 47;
int ss = 0;
int day = 1;
int month = 1;
int year = 2026;
unsigned long lastTick = 0;
unsigned long bootTime = 0;

Screen currentScreen = SCREEN_PIN;

const char* menuItems[] = { "MOOD", "TOOLS", "WEATHER", "SETTINGS", "PHONE" };
const int MENU_COUNT = 5;
int selectedMenu = 0;

bool touching = false;
int touchStartX = 0, touchStartY = 0, lastTouchX = 0, lastTouchY = 0;
unsigned long touchStartTime = 0;

float baselineMag = 16384.0;
float shakeEnergy = 0;
unsigned long shakeOverlayUntil = 0;
bool shakeActive = false;
int consecutiveTierHits = 0;
unsigned long shakeCooldownUntil = 0;

const char* moodNames[] = { "HAPPY", "CALM", "TIRED", "STRESSED", "MEH", "CHAOS" };
const char* moodResponses[] = {
  "AGENT ENERGY: 100%",
  "STEALTH MODE: READY",
  "MISSION: GET SOME REST",
  "BREATHE, AGENT.",
  "SYSTEM STATUS: SURVIVING",
  "CHAOS LEVEL"
};
const int MOOD_COUNT = 6;
const int CHAOS_INDEX = 5; // index of "CHAOS" in moodNames — gets the special 2-stage animation
int selectedMood = 0;

bool moodResponseActive = false;
int moodResponseIndex = 0;
unsigned long moodResponseStart = 0;
unsigned long moodResponseUntil = 0;
bool moodResponsePhaseDrawn = false;

int moodLogOffset = 0;

bool weatherReady = false;
bool weatherFetchFailed = false;
bool weatherIsDay = true;
unsigned long weatherLastUpdated = 0;
float weatherTemp = 0;
float weatherFeelsLike = 0;
float weatherLow = 0;
float weatherHigh = 0;
int weatherCode = 0;
String weatherCondition = "CLEAR";
bool weatherLoading = false;
long weatherUpdatedEpoch = 0;
bool weatherLoadedFromCache = false;

String enteredPin = "";
int pinAttempts = 0;
bool pinUnlocked = false;
unsigned long pinLockoutUntil = 0;

// ---- Tools state ----
int selectedTool = 0; // 0=Timer, 1=Stopwatch

// Timer state
unsigned long timerDuration = 300000; // 5 minutes in ms
unsigned long timerStartTime = 0;
bool timerRunning = false;
bool timerFinished = false;
unsigned long timerAlertUntil = 0;

// Stopwatch state
unsigned long stopwatchStartTime = 0;
unsigned long stopwatchElapsedMs = 0;
bool stopwatchRunning = false;
int timerPresetIndex = 2; // 5 min, matches timerDuration above

int preFlashBrightness = 100;

// ---- Spy scanner ----
float scanAngle = 0;
unsigned long scanBlipTime[SCAN_MAX_BLIPS] = {0};
int scanBlipX[SCAN_MAX_BLIPS] = {0};
int scanBlipY[SCAN_MAX_BLIPS] = {0};
bool scanBlipActive[SCAN_MAX_BLIPS] = {false};

// ---- Idle auto-lock ----
unsigned long lastActivityMillis = 0;

// ---- Settings ----
SettingsSubScreen settingsSubScreen = SETTINGS_MENU;
const char* settingsItems[] = { "DISPLAY", "CHANGE PIN", "SYSTEM" };
const int SETTINGS_COUNT = 3;
int selectedSetting = 0;

const char* systemItems[] = { "SYSTEM INFO", "FACTORY RESET", "ABOUT WOOHP" };
const int SYSTEM_COUNT = 3;
int selectedSystem = 0;

const char* themeNames[] = { "WOOHP CLASSIC", "MATRIX", "CYBERPUNK" };
const int THEME_COUNT = 3;
int selectedTheme = THEME_CLASSIC;

int screenTimeoutMinutes = 10;

bool displaySleeping = false;
unsigned long wakePinDeadline = 0;
unsigned long sleepStartedMillis = 0;
bool sleepBacklightOff = false;

String pinNewBuffer = "";
String pinEntryBuffer = "";

bool lowBatteryShown = false;
