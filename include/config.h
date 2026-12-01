#pragma once
#include <Arduino.h>

// ------------------------------------------------------------
// THE_STANDARD — retro WOOHP
// ------------------------------------------------------------
#define CLASSIC_COL_BG       0x0000
#define CLASSIC_COL_TEXT     0xFFFF
#define CLASSIC_COL_CHROME   0xBDF7
#define CLASSIC_COL_PINK     0xF81F
#define CLASSIC_COL_PURPLE   0x801F
#define CLASSIC_COL_DIM      0x7BEF

// ------------------------------------------------------------
// THE_TERMINAL — dark terminal
// ------------------------------------------------------------
#define MATRIX_COL_BG        0x0000
#define MATRIX_COL_TEXT      0x07E0
#define MATRIX_COL_CHROME    0x67F0
#define MATRIX_COL_PINK      0x05E0
#define MATRIX_COL_PURPLE    0x03A0
#define MATRIX_COL_DIM       0x3BE7

// ------------------------------------------------------------
// THE_CYBERPUNK — neon
// ------------------------------------------------------------
#define CYBER_COL_BG         0x010B
#define CYBER_COL_TEXT       0xE7FF
#define CYBER_COL_CHROME     0x7DFF
#define CYBER_COL_PINK      0xF81F
#define CYBER_COL_PURPLE     0x6B5F
#define CYBER_COL_DIM        0x4D7A

extern uint16_t COL_BG;
extern uint16_t COL_TEXT;
extern uint16_t COL_CHROME;
extern uint16_t COL_PINK;
extern uint16_t COL_PURPLE;
extern uint16_t COL_DIM;

// ---- Touch (CST816S) ----
#define TOUCH_SDA 6
#define TOUCH_SCL 7
#define CST816S_ADDR 0x15

// ---- IMU (QMI8658) ----
#define QMI8658_ADDR 0x6B

// ---- Gesture tuning ----
#define SWIPE_DISTANCE 35
#define TAP_DISTANCE 20
#define TAP_TIME 500

// ---- Shared list layout ----
#define LIST_START_Y 76
#define LIST_SPACING 28
#define LIST_SELECTOR_X 40
#define LIST_ITEM_X 58

#define MOOD_LIST_START_Y 90
#define MOOD_LIST_SPACING 21

#define TOOL_COUNT 5 // Timer, Stopwatch, Flash, Activity, Snake
#define DAILY_STEP_GOAL 6000UL

// ---- Shared START/STOP button hit zone (Timer & Stopwatch) ----
#define ACTION_BUTTON_Y 150
#define ACTION_BUTTON_HALF_HEIGHT 10
#define ACTION_BUTTON_X_MIN 80
#define ACTION_BUTTON_X_MAX 160

// ---- Navigation hint layout ----
#define NAV_HINT_TEXT_Y 205  // "SWIPE RIGHT: BACK" caption on full-screen tool views
// Right-pointing chevron = "swipe right to go back". The round screen's
// visible circle is only ~170px wide at y=205 (x range ~35-205), so the
// chevron (drawn as a 10px triangle) must sit at x<=195 or its tip gets
// clipped by the bezel. 190 leaves a small margin.
#define BACK_CHEVRON_X 190

// ---- Mood log paging ----
#define MOOD_LOG_PAGE_SIZE 4

// ---- PIN keypad: 3 columns x 4 rows of round keys ----
// Shared by the draw code (display.cpp) and the tap hit-testing (touch.cpp).
// A tap picks the NEAREST key within PIN_HIT_R, so there are no dead gaps
// between keys.
static const int PIN_COLS[3] = {72, 120, 168};
static const int PIN_ROWS[4] = {118, 148, 178, 208};
static const char PIN_KEY_LAYOUT[4][3] = {
    {'1', '2', '3'},
    {'4', '5', '6'},
    {'7', '8', '9'},
    {'C', '0', '<'}};
#define PIN_KEY_R 13
#define PIN_HIT_R 22
#define PIN_PROMPT_Y 74
#define PIN_DOTS_Y 92
#define PIN_DOT_SPACING 22
#define PIN_SUCCESS_MS 1000 // "CLEARANCE GRANTED" screen (was 2000)

// Wrong-PIN lockout: consecutive failures -> seconds locked out
#define PIN_LOCK_AFTER_3 30
#define PIN_LOCK_AFTER_4 60
#define PIN_LOCK_AFTER_5_PLUS 300

// ---- Shake tuning (single state: WHOA only) ----
#define SHAKE_DEAD_ZONE   3000
#define SHAKE_WHOA_THRESH 12000

// ---- Mood log ----
#define MAX_MOOD_ENTRIES 50

// ---- Wi-Fi + real clock (NTP) ----
#define NTP_SERVER    "pool.ntp.org"
// Athens/Greece timezone with automatic DST switching (EET <-> EEST)
#define TZ_ATHENS     "EET-2EEST,M3.5.0/3,M10.5.0/4"

// ---- Settings menu + sub-screens ----
// Reuses LIST_START_Y / LIST_SPACING / LIST_SELECTOR_X / LIST_ITEM_X above
// for the Settings list and the System list.

// ---- Display settings: two adjustable rows on ONE screen ----
// Each row: label above, value in the middle, left and right chevrons. Tap
// the left third to step down, the right third to step up (on THEME the
// middle also steps forward). Hold on TIMEOUT to repeat in bigger steps.
#define DISPLAY_ROW_THEME 0
#define DISPLAY_ROW_TIMEOUT 1
#define DISPLAY_ROW_COUNT 2
static const int DISPLAY_ROW_Y[DISPLAY_ROW_COUNT] = {92, 134};
#define DISPLAY_ROW_HIT_HALF_H 20
#define DISPLAY_LEFT_ZONE_X 90   // x < this  -> step down
#define DISPLAY_RIGHT_ZONE_X 150 // x >= this -> step up
#define DISPLAY_CHEVRON_LEFT_X 52
#define DISPLAY_CHEVRON_RIGHT_X 188
#define TIMEOUT_STEP 1
#define TIMEOUT_HOLD_STEP 5

// ---- Spy scanner (radar sweep) ----
#define SCAN_CENTER_X 120
#define SCAN_CENTER_Y 112
#define SCAN_RADIUS 47


// ---- Battery ----
// Flip HAS_BATTERY to 1 once a LiPo is connected to the board's battery
// header
#define HAS_BATTERY 1
#define BAT_ADC_PIN 1
#define BAT_DIVIDER_RATIO 3.0f
// Fine-tune against a multimeter: BAT_CAL_FACTOR = multimeter mV / reported mV
#define BAT_CAL_FACTOR 1.0f
#define BAT_SAMPLE_INTERVAL_MS 5000
#define BAT_LOW_PERCENT 15
#define BAT_CRITICAL_PERCENT 5

// ---- Display sleep ----
// On battery the backlight is the biggest drain, so after this long asleep
// (dim "zZZ" face first) the backlight goes fully off; double-tap still
// wakes it. 0 = keep the dim face on forever (current USB behaviour).
#define SLEEP_BACKLIGHT_OFF_AFTER_MS (HAS_BATTERY ? 8000 : 0)

// ---- Timer presets (minutes). Tap the time on the Timer screen to cycle. ----
static const int TIMER_PRESETS_MIN[] = {1, 3, 5, 10, 15, 25};
#define TIMER_PRESET_COUNT 6


// ---- Home-screen pet ("BLIP") ----
// Set PET_ENABLED to 0 to get the original "AGENT READY <3" row back.
#define PET_ENABLED 1
#define PET_NAME "BLIP"
#define PET_FRAME_MS 100             // ~10 fps while awake
#define PET_SLEEP_FRAME_MS 400       // slow redraw while it naps (saves battery)
#define PET_X_MIN 56                 // walking range (centre of the pet)
#define PET_X_MAX 184
#define PET_GROUND_Y 164             // y of the pet's feet
#define PET_SLEEP_AFTER_MS 60000UL   // no touch for this long -> it naps
#define PET_NIGHT_SLEEP_AFTER_MS 20000UL // 23:00-07:00 it naps sooner
#define PET_SUNGLASSES_AT 25         // pets needed to earn the spy shades


// ============================================================
// PERFORMANCE
// ============================================================

// ---- Framebuffer ----
// 1 = keep the 240x240 framebuffer (16-bit, 115 KB) in the 2 MB PSRAM. This frees internal
//     RAM for Wi-Fi/TLS/BLE and removes the 8->16-bit conversion on every push.
//     If PSRAM is missing or can't be used, the code falls back to the old 8-bit
//     framebuffer in internal RAM automatically.
// 0 = always use the old 8-bit framebuffer in internal RAM.
#define PSRAM_FRAMEBUFFER 1

// ---- Partial screen updates ----
// Animations redraw the whole sprite in memory (cheap) but only send the rows that can
// actually change to the display (the slow part). Row ranges are [start, end).
#define HOME_PET_BAND_Y0 124   // BLIP lives in y 126..166 (see pet.cpp)
#define HOME_PET_BAND_Y1 170   // battery bar starts at y 170
#define SCAN_BAND_Y0 60        // activity radar and step progress
#define SCAN_BAND_Y1 220
#define WEATHER_ANIM_BAND_Y0 70 // animated icon is y 80..135
#define WEATHER_ANIM_BAND_Y1 140
#define BREATH_BAND_Y0 66      // breathing circle is y 69..185
#define BREATH_BAND_Y1 190

// ---- Redraw rates ----
#define STOPWATCH_FRAME_MS 80  // was 50 ms (20 fps); the digits are unreadable that fast anyway
#define TIMER_POLL_MS 100      // how often the timer checks whether a redraw is needed;
                               // it only redraws when the shown second / ring tick changes

// ---- Screen-change wipe (display.cpp: clearScreen) ----
// Delay between wipe bars. Was 8 ms (~100 ms of dead time on every screen change).
// 0 = no delay at all (the SPI writes already make the wipe visible).
#define SCREEN_WIPE_STEP_MS 0

// ---- Main loop ----
// loop() sleeps this long when it has nothing to do, instead of spinning at 100% CPU.
#define LOOP_IDLE_DELAY_MS 2
#define PHONE_POLL_MS 20       // how often loop() checks for completed ANCS data

// ---- Diagnostics ----
// 1 = print free heap / PSRAM / loop timing on the Serial Monitor every 5 s.
// Look for "max loop" - that is the longest the UI thread was blocked in that window.
#define PERF_LOG 1
#define PERF_LOG_INTERVAL_MS 5000
