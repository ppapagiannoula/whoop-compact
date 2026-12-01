#pragma once

#include <cstdint>
#include "config.h"

// Creates the 240x240 UI framebuffer (16-bit in PSRAM when possible, else 8-bit in
// internal RAM). Call once in setup(), after tft.init().
void initFramebuffer();
bool framebufferInPsram();

// Starts a frame. Returns true when it also played the screen-change wipe (the display now
// shows a half-wiped old screen, so this frame MUST be pushed in full).
bool clearScreen();

// Partial updates. Draw the whole frame into the sprite as usual, then:
//   uint32_t token (static, per screen);  clearScreen();  ...draw...
//   if (bandPushAllowed(token, wiped)) pushSpriteRows(y0, y1); else sprite.pushSprite(0, 0);
// bandPushAllowed() is true only when the previous frame on the glass came from the same
// caller and nothing else has drawn since, so rows outside [y0, y1) are known to be current.
bool bandPushAllowed(uint32_t &token, bool wiped);
void pushSpriteRows(int y0, int y1); // sends rows y0..y1-1 of the sprite, full width

void drawTopTitle(const char* title);
void drawHeart(int x, int y, int size, uint16_t color);
void drawChevron(int x, int y, int direction, uint16_t color);
void drawBackChevron(int y);
void bootAnimation();

// Draws an integer value followed by a small manually-drawn degree mark
// (the default GLCD font has no '°' glyph — it renders as a solid block).
// (x, y) is the center point the whole "NN°" block occupies.
void drawDegreeValue(int value, int x, int y, uint8_t textSize, uint16_t color);

// ---- Shared navigation UI ----
void drawSelectableList(const char* const items[], int count, int selectedIndex, int startY, int spacing);
void drawStartStopButton(bool running, int y = ACTION_BUTTON_Y);

void drawPinScreen();
void drawPinDenial();
void drawPinSuccess();
void drawPinLockout(int secondsLeft);
void drawPinEasterEgg(const char* line1, const char* line2);

// Shared 3x4 numeric keypad, used by both the unlock screen above and the
// Settings > Change PIN flow below.
void drawPinKeypad(const char* title, const char* prompt, const String& value,
                   char pressedKey = 0, int dotsShift = 0, bool error = false);

void drawHomeScreen(bool petFrameOnly = false); // true: only BLIP changed, push just his rows
void drawHeartRain();      // easter egg: tap the heart on Home 5 times
void drawLowBatteryScreen(); // shown once when the battery hits the critical level
void drawMenuScreen();
void drawToolsScreen();
void drawMissionsScreen(bool justCompleted = false); // today's agent task (opened from Home)
void drawTimerScreen();
void drawTimerAlert();
void drawStopwatchScreen();
void drawFlashScreen();
void drawScanScreen(bool animFrameOnly = false); // true: only the radar changed
void drawSnakeScreen();
void startSnakeGame();
void updateSnakeGame();
void setSnakeDirection(int dx, int dy);
void handleSnakeTap(int x, int y);
void drawSectionScreen(const char* title);
void drawWeatherScreen(bool animFrameOnly = false); // true: only the icon changed
void drawShakeReaction(int meterPercent);

void drawMoodScreen();
void drawSaveAnimation();
void drawMoodResponse();
void drawMoodLogScreen();
void moodLogOpen();               // opens the log on its first view
void moodLogChangePage(int dir);  // +1 / -1: next / previous view
void moodLogTap(int x, int y);
void startBreathingAnimation();
void updateBreathingAnimation();
void redrawBreathingAnimation(); // forces a frame (used when the screen was covered)
void finishBreathingAnimation();
void drawPhoneScreen();
void drawNotificationScreen();
void drawUpsideDownScreen();

// ---- Settings ----
void drawSettingsMenu();
void drawDisplayScreen();
void drawSystemMenu();
void drawSystemInfoScreen();
void drawFactoryResetScreen();
void drawMatrixRainAnimation();
void drawAboutScreen();
void drawAboutScanAnimation();
void drawSleepScreen(int tick);
void drawWakeAnimation();
void drawChangePinNewScreen();
void drawChangePinConfirmScreen();
void drawPinChangedScreen();
void drawPinMismatchScreen();
void drawBatteryScreen();   // System > Battery diagnostics
