#include "touch.h"
#include "pet.h"
#include <Wire.h>
#include "config.h"
#include "globals.h"
#include "display.h"
#include "imu.h"
#include "mood.h"
#include "weather.h"
#include "settings.h"
#include "battery.h"
#include "net.h"
#include "wifitime.h"
#include "phone_notifications.h"
#include "navigation.h"
#include "events.h"
#include "missions.h"
#include "steps.h"

// ============================================================
// Settings > Display: two rows (theme / timeout)
// ============================================================

static int displayRowAt(int y)
{
  for (int i = 0; i < DISPLAY_ROW_COUNT; i++)
  {
    if (abs(y - DISPLAY_ROW_Y[i]) <= DISPLAY_ROW_HIT_HALF_H)
      return i;
  }
  return -1;
}

// dir: -1 = step down/back, +1 = step up/forward; big = held (larger step)
static void stepDisplayRow(int row, int dir, bool big)
{
  if (row == DISPLAY_ROW_THEME)
  {
    int next = (selectedTheme + dir + THEME_COUNT) % THEME_COUNT;
    setDisplayTheme(next);
    selectedTheme = next;
  }
  else if (row == DISPLAY_ROW_TIMEOUT)
  {
    int step = big ? TIMEOUT_HOLD_STEP : TIMEOUT_STEP;
    int next = constrain(screenTimeoutMinutes + dir * step, 1, 60);
    if (next != screenTimeoutMinutes)
      setScreenTimeoutMinutes(next);
  }
  drawDisplayScreen();
}

void handleDisplayHold(int row, int dir)
{
  if (currentScreen == SCREEN_SETTINGS && settingsSubScreen == SETTINGS_DISPLAY)
    stepDisplayRow(row, dir, true);
}

static void handleDisplaySettingsTap(int x, int y)
{
  int row = displayRowAt(y);
  if (row < 0)
    return;

  if (x < DISPLAY_LEFT_ZONE_X)
    stepDisplayRow(row, -1, false);
  else if (x >= DISPLAY_RIGHT_ZONE_X)
    stepDisplayRow(row, +1, false);
  else if (row == DISPLAY_ROW_THEME)
    stepDisplayRow(row, +1, false);
}

bool readTouch(int &x, int &y)
{
  if (i2cMutex != nullptr)
    xSemaphoreTake(i2cMutex, portMAX_DELAY);

  Wire.beginTransmission(CST816S_ADDR);
  Wire.write(0x02);
  uint8_t writeError = Wire.endTransmission(false);
  if (writeError != 0)
  {
    if (i2cMutex != nullptr)
      xSemaphoreGive(i2cMutex);
    i2cRecoverIfNeeded();
    return false;
  }

  Wire.requestFrom(CST816S_ADDR, 6);
  if (Wire.available() < 6)
  {
    if (i2cMutex != nullptr)
      xSemaphoreGive(i2cMutex);
    i2cRecoverIfNeeded();
    return false;
  }

  uint8_t data[6];
  for (int i = 0; i < 6; i++)
    data[i] = Wire.read();

  i2cNoteSuccess();
  uint8_t touchPoints = data[0] & 0x0F;
  if (touchPoints == 0)
  {
    if (i2cMutex != nullptr)
      xSemaphoreGive(i2cMutex);
    return false;
  }

  x = ((data[1] & 0x0F) << 8) | data[2];
  y = ((data[3] & 0x0F) << 8) | data[4];
  if (i2cMutex != nullptr)
    xSemaphoreGive(i2cMutex);
  return true;
}

// ============================================================
// SWIPE ROUTING
// ============================================================

void handleSwipe(int startX, int startY, int endX, int endY)
{
  if (!pinUnlocked && currentScreen != SCREEN_PIN)
  {
    enteredPin = "";
    navigateTo(SCREEN_PIN);
    return;
  }

  if (currentScreen == SCREEN_NOTIFICATION)
  {
    navigateBack();
    return;
  }

  if (currentScreen == SCREEN_BREATHING)
  {
    finishBreathingAnimation();
    return;
  }

  int dx = endX - startX;
  int dy = endY - startY;
  bool vertical = abs(dy) > abs(dx);
  bool horizontal = abs(dx) > abs(dy);

  if (currentScreen == SCREEN_PIN)
  {
  }

  else if (currentScreen == SCREEN_HOME)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    {
      navigateTo(SCREEN_MENU);
    }
    else if (dx < -SWIPE_DISTANCE && horizontal)
    { // swipe left = today's agent task (no menu entry on purpose)
      navigateTo(SCREEN_MISSIONS);
    }
  }

  else if (currentScreen == SCREEN_MENU)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    {
      selectedMenu--;
      if (selectedMenu < 0)
        selectedMenu = MENU_COUNT - 1;
      drawMenuScreen();
    }
    else if (dy > SWIPE_DISTANCE && vertical)
    {
      selectedMenu++;
      if (selectedMenu >= MENU_COUNT)
        selectedMenu = 0;
      drawMenuScreen();
    }
    else if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_TOOLS)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    {
      selectedTool--;
      if (selectedTool < 0)
        selectedTool = TOOL_COUNT - 1;
      drawToolsScreen();
    }
    else if (dy > SWIPE_DISTANCE && vertical)
    {
      selectedTool++;
      if (selectedTool >= TOOL_COUNT)
        selectedTool = 0;
      drawToolsScreen();
    }
    else if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_TIMER || currentScreen == SCREEN_STOPWATCH)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_FLASH)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back, restore normal brightness
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_SCAN)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_SNAKE)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
      navigateBack();
    else if (abs(dx) > abs(dy))
      setSnakeDirection(dx > 0 ? 1 : -1, 0);
    else
      setSnakeDirection(0, dy > 0 ? 1 : -1);
  }

  else if (currentScreen == SCREEN_MISSIONS)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
      navigateBack();
  }

  else if (currentScreen == SCREEN_MOOD)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    {
      selectedMood--;
      if (selectedMood < 0)
        selectedMood = MOOD_COUNT - 1;
      drawMoodScreen();
    }
    else if (dy > SWIPE_DISTANCE && vertical)
    {
      selectedMood++;
      if (selectedMood >= MOOD_COUNT)
        selectedMood = 0;
      drawMoodScreen();
    }
    else if (dx < -SWIPE_DISTANCE && horizontal)
    { // left = open log
      moodLogOpen();
    }
    else if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back to menu
      navigateBack();
    }
  }

  else if (currentScreen == SCREEN_MOOD_LOG)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    { // up = next view (week / mix / 24h ring)
      moodLogChangePage(1);
    }
    else if (dy > SWIPE_DISTANCE && vertical)
    { // down = previous view
      moodLogChangePage(-1);
    }
    else if (dx > SWIPE_DISTANCE && horizontal)
    {                    // right = back
      moodLogOffset = 0; // reset offset when leaving mood log
      currentScreen = SCREEN_MOOD;
      drawMoodScreen();
    }
  }

  else if (currentScreen == SCREEN_WEATHER)
  {
    if (dx > SWIPE_DISTANCE && horizontal)
    { // right = back
      currentScreen = SCREEN_MENU;
      drawMenuScreen();
    }
  }

  else if (currentScreen == SCREEN_PHONE)
  {
    if (dy < -SWIPE_DISTANCE && vertical)
    {
      scrollPhoneNotifications(1);
      drawPhoneScreen();
    }
    else if (dy > SWIPE_DISTANCE && vertical)
    {
      scrollPhoneNotifications(-1);
      drawPhoneScreen();
    }
    else if (dx > SWIPE_DISTANCE && horizontal)
      navigateBack();
  }

  else if (currentScreen == SCREEN_SETTINGS)
  {
    if (settingsSubScreen == SETTINGS_MENU)
    {
      if (dy < -SWIPE_DISTANCE && vertical)
      {
        selectedSetting--;
        if (selectedSetting < 0)
          selectedSetting = SETTINGS_COUNT - 1;
        drawSettingsMenu();
      }
      else if (dy > SWIPE_DISTANCE && vertical)
      {
        selectedSetting++;
        if (selectedSetting >= SETTINGS_COUNT)
          selectedSetting = 0;
        drawSettingsMenu();
      }
      else if (dx > SWIPE_DISTANCE && horizontal)
      { // right = back to main menu
        currentScreen = SCREEN_MENU;
        drawMenuScreen();
      }
    }
    else if (settingsSubScreen == SETTINGS_DISPLAY)
    {
      if (dx > SWIPE_DISTANCE && horizontal)
        navigateBack();
    }
    else if (settingsSubScreen == SETTINGS_SYSTEM)
    {
      if (dy < -SWIPE_DISTANCE && vertical)
      {
        selectedSystem--;
        if (selectedSystem < 0)
          selectedSystem = SYSTEM_COUNT - 1;
        drawSystemMenu();
      }
      else if (dy > SWIPE_DISTANCE && vertical)
      {
        selectedSystem++;
        if (selectedSystem >= SYSTEM_COUNT)
          selectedSystem = 0;
        drawSystemMenu();
      }
      else if (dx > SWIPE_DISTANCE && horizontal)
      {
        navigateBack();
      }
    }
    else if (settingsSubScreen == SETTINGS_SYSTEM_INFO ||
             settingsSubScreen == SETTINGS_ABOUT)
    {
      if (dx > SWIPE_DISTANCE && horizontal)
        navigateBack();
    }
    else if (settingsSubScreen == SETTINGS_PIN_NEW || settingsSubScreen == SETTINGS_PIN_CONFIRM)
    {
      if (dx > SWIPE_DISTANCE && horizontal)
      { // cancel the PIN change
        navigateBack();
      }
    }
  }
}

// ============================================================
// PIN TAP HANDLING
// ============================================================
static char pinKeypadHit(int x, int y)
{
  int bestR = -1, bestC = -1;
  long bestD = (long)PIN_HIT_R * PIN_HIT_R + 1;
  for (int r = 0; r < 4; r++)
  {
    for (int c = 0; c < 3; c++)
    {
      long dx = x - PIN_COLS[c];
      long dy = y - PIN_ROWS[r];
      long d = dx * dx + dy * dy;
      if (d < bestD)
      {
        bestD = d;
        bestR = r;
        bestC = c;
      }
    }
  }
  return (bestR < 0) ? 0 : PIN_KEY_LAYOUT[bestR][bestC];
}

static bool pinEasterEgg(const String &pin)
{
  if (pin == "1337")
    drawPinEasterEgg("ELITE AGENT", "NICE TRY, H4X0R");
  else if (pin == "0007")
    drawPinEasterEgg("LICENSE TO SPY", "WRONG SPY, THOUGH");
  else if (pin == "0000")
    drawPinEasterEgg("REALLY?", "FIRST THING TRIED");
  else if (pin == "1234")
    drawPinEasterEgg("TOO EASY", "AGENTS DO BETTER");
  else
    return false;
  return true;
}

static void pinFeedback(const char *title, const char *prompt, const String &value, char key)
{
  drawPinKeypad(title, prompt, value, key, 0, false);
  delay(45);
}

void handlePinTap(int x, int y)
{
  // Locked out after repeated wrong PINs — ignore taps until it expires.
  if (pinLockoutUntil > 0 && millis() < pinLockoutUntil)
    return;

  char key = pinKeypadHit(x, y);
  if (key == 0)
    return;

  if (key == '<')
  {
    if (enteredPin.length() > 0)
      enteredPin.remove(enteredPin.length() - 1);
    drawPinScreen();
    return;
  }

  if (key == 'C')
  {
    enteredPin = "";
    drawPinScreen();
    return;
  }

  if (enteredPin.length() >= 4)
    return;

  enteredPin += String(key);
  pinFeedback("AGENT ACCESS", "ENTER PIN", enteredPin, key);
  drawPinScreen();

  if (enteredPin.length() < 4)
    return;

  if (enteredPin == getUnlockPin())
  {
    pinUnlocked = true;
    pinAttempts = 0;
    wakePinDeadline = 0;
    drawPinSuccess();
    delay(PIN_SUCCESS_MS);
    currentScreen = SCREEN_HOME;
    lastActivityMillis = millis();
    drawHomeScreen();
    return;
  }

  // Wrong PIN
  pinAttempts++;
  if (pinEasterEgg(enteredPin))
    delay(1400);

  const int shake[] = {-8, 8, -6, 6, -3, 3, 0};
  for (int i = 0; i < 7; i++)
  {
    drawPinKeypad("AGENT ACCESS", "ACCESS DENIED", enteredPin, 0, shake[i], true);
    delay(35);
  }
  delay(250);
  enteredPin = "";

  if (pinAttempts >= 3)
  {
    unsigned long secs = (pinAttempts == 3)   ? PIN_LOCK_AFTER_3
                         : (pinAttempts == 4) ? PIN_LOCK_AFTER_4
                                              : PIN_LOCK_AFTER_5_PLUS;
    pinLockoutUntil = millis() + secs * 1000UL;
    drawPinLockout((int)secs);
  }
  else
  {
    drawPinScreen();
  }
}

static void handleChangePinTap(int x, int y)
{
  char key = pinKeypadHit(x, y);
  if (key == 0)
    return;

  bool isNewStage = (settingsSubScreen == SETTINGS_PIN_NEW);
  String *buf = isNewStage ? &pinNewBuffer : &pinEntryBuffer;

  if (key == '<')
  {
    if (buf->length() > 0)
      buf->remove(buf->length() - 1);
    isNewStage ? drawChangePinNewScreen() : drawChangePinConfirmScreen();
    return;
  }

  if (key == 'C')
  {
    *buf = "";
    isNewStage ? drawChangePinNewScreen() : drawChangePinConfirmScreen();
    return;
  }

  if (buf->length() >= 4)
    return;

  *buf += String(key);

  if (buf->length() < 4)
  {
    isNewStage ? drawChangePinNewScreen() : drawChangePinConfirmScreen();
    return;
  }

  // Just completed 4 digits
  if (isNewStage)
  {
    settingsSubScreen = SETTINGS_PIN_CONFIRM;
    pinEntryBuffer = "";
    drawChangePinConfirmScreen();
    return;
  }

  // Confirmation stage complete — compare
  if (pinEntryBuffer == pinNewBuffer)
  {
    setUnlockPin(pinNewBuffer);
    drawPinChangedScreen();
    delay(1500);
  }
  else
  {
    drawPinMismatchScreen();
    delay(1500);
  }
  pinNewBuffer = "";
  pinEntryBuffer = "";
  settingsSubScreen = SETTINGS_MENU;
  drawSettingsMenu();
}

// ============================================================
// TAP ROUTING
// ============================================================

void handleTap(int x, int y)
{
  if (lowBatteryShown)
  {
    lowBatteryShown = false;
    renderCurrentScreen();
    return;
  }

  if (!pinUnlocked && currentScreen != SCREEN_PIN)
  {
    currentScreen = SCREEN_PIN;
    enteredPin = "";
    drawPinScreen();
    return;
  }

  if (currentScreen == SCREEN_NOTIFICATION)
  {
    navigateBack();
    return;
  }

  if (currentScreen == SCREEN_BREATHING)
  {
    finishBreathingAnimation();
    return;
  }

  // PIN screen takes priority
  if (currentScreen == SCREEN_PIN)
  {
    handlePinTap(x, y);
    return;
  }

  if (currentScreen == SCREEN_HOME)
  {
    // Easter egg: tap the pet (or the "<3" when the pet is off) five times
    // within 3 seconds.
    static unsigned long heartFirstTap = 0;
    static int heartTaps = 0;
#if PET_ENABLED
    // The pet steps aside at hh:mm == hh:hh ("MAKE A WISH"), so don't count it then.
    bool onHeart = petHit(x, y) && !(wifiTimeSynced && hh == mm);
#else
    bool onHeart = (y >= 136 && y <= 162 && x >= 140 && x <= 178);
#endif
    if (onHeart)
    {
#if PET_ENABLED
      petPet();
      drawHomeScreen(); // react right away instead of waiting for the next frame
#endif
      unsigned long now = millis();
      if (heartTaps == 0 || now - heartFirstTap > 3000)
      {
        heartFirstTap = now;
        heartTaps = 0;
      }
      heartTaps++;
      if (heartTaps >= 5)
      {
        heartTaps = 0;
        drawHeartRain();
        drawHomeScreen();
      }
    }
    else
    {
      heartTaps = 0;
      // Tap the "WOOHP SYSTEM" header = today's agent task (same as swiping left).
      if (y <= 44 && x >= 70 && x <= 175)
      {
        navigateTo(SCREEN_MISSIONS);
        return;
      }
      // Clock not synced yet: tap the time to retry the hotspot right now.
      if (!wifiTimeSynced && y >= 70 && y <= 135 && netStatus != NET_CONNECTING)
      {
        requestNet(NET_REQ_TIME);
        netStatus = NET_CONNECTING;
        drawHomeScreen();
      }
    }
    return;
  }

  if (currentScreen == SCREEN_MENU)
  {
    for (int i = 0; i < MENU_COUNT; i++)
    {
      int itemY = LIST_START_Y + i * LIST_SPACING;
      if (abs(y - itemY) <= 18)
      {
        selectedMenu = i;
        switch (i)
        {
        case 0:
          currentScreen = SCREEN_MOOD;
          selectedMood = 0;
          drawMoodScreen();
          break;
        case 1:
          currentScreen = SCREEN_TOOLS;
          selectedTool = 0;
          drawToolsScreen();
          break;
        case 2:
          currentScreen = SCREEN_WEATHER;
          if (weatherNeedsRefresh() && !weatherLoading)
            requestWeatherFetch();
          drawWeatherScreen();
          break;
        case 3:
          currentScreen = SCREEN_SETTINGS;
          settingsSubScreen = SETTINGS_MENU;
          selectedSetting = 0;
          drawSettingsMenu();
          break;
        case 4:
          currentScreen = SCREEN_PHONE;
          drawPhoneScreen();
          break;
        }
        return;
      }
    }
  }

  else if (currentScreen == SCREEN_MOOD_LOG)
  {
    moodLogTap(x, y);
  }

  else if (currentScreen == SCREEN_PHONE)
  {
    if (x < 110 && y >= 180)
    {
      clearPhoneNotifications();
      drawPhoneScreen();
    }
  }

  else if (currentScreen == SCREEN_TOOLS)
  {
    for (int i = 0; i < TOOL_COUNT; i++)
    {
      int itemY = LIST_START_Y + i * LIST_SPACING;
      if (abs(y - itemY) <= 16)
      {
        selectedTool = i;
        switch (i)
        {
        case 0:
          currentScreen = SCREEN_TIMER;
          timerRunning = false;
          timerFinished = false;
          timerStartTime = 0;
          drawTimerScreen();
          break;
        case 1:
          currentScreen = SCREEN_STOPWATCH;
          stopwatchRunning = false;
          stopwatchStartTime = 0;
          stopwatchElapsedMs = 0;
          drawStopwatchScreen();
          break;
        case 2:
          preFlashBrightness = getBrightness();
          setBrightness(100);
          currentScreen = SCREEN_FLASH;
          drawFlashScreen();
          break;
        case 3:
          scanAngle = 0;
          for (int b = 0; b < SCAN_MAX_BLIPS; b++)
            scanBlipActive[b] = false;
          currentScreen = SCREEN_SCAN;
          drawScanScreen();
          break;
        case 4:
          startSnakeGame();
          break;
        }
        return;
      }
    }
  }

  else if (currentScreen == SCREEN_TIMER)
  {
    // Check if we're showing an alert
    if (timerFinished && millis() < timerAlertUntil)
    {
      // Tap anywhere to dismiss alert
      timerFinished = false;
      timerRunning = false;
      timerAlertUntil = 0;
      drawTimerScreen();
    }
    else if (!timerRunning && abs(y - 110) <= 24)
    {
      // Tap the time to cycle presets (1/3/5/10/15/25 min)
      timerPresetIndex = (timerPresetIndex + 1) % TIMER_PRESET_COUNT;
      timerDuration = (unsigned long)TIMER_PRESETS_MIN[timerPresetIndex] * 60000UL;
      drawTimerScreen();
    }
    else if (abs(y - ACTION_BUTTON_Y) <= ACTION_BUTTON_HALF_HEIGHT && x > ACTION_BUTTON_X_MIN && x < ACTION_BUTTON_X_MAX)
    {
      // Tap on the START/STOP button (drawStartStopButton in display_tools.cpp)
      timerRunning = !timerRunning;
      if (timerRunning)
      {
        timerStartTime = millis();
        timerFinished = false;
      }
      drawTimerScreen();
    }
  }

  else if (currentScreen == SCREEN_STOPWATCH)
  {
    // Tap on the START/STOP button (drawStartStopButton in display_tools.cpp)
    if (abs(y - ACTION_BUTTON_Y) <= ACTION_BUTTON_HALF_HEIGHT && x > ACTION_BUTTON_X_MIN && x < ACTION_BUTTON_X_MAX)
    {
      if (stopwatchRunning)
      {
        // Stop: bank the time so the display keeps showing it
        stopwatchElapsedMs += millis() - stopwatchStartTime;
        stopwatchRunning = false;
      }
      else
      {
        stopwatchStartTime = millis();
        stopwatchRunning = true;
      }
      drawStopwatchScreen();
    }
    else if (!stopwatchRunning && stopwatchElapsedMs > 0 && abs(y - 110) <= 24)
    {
      // Tap the stopped time to reset it
      stopwatchElapsedMs = 0;
      drawStopwatchScreen();
    }
  }

  else if (currentScreen == SCREEN_WEATHER)
  {
    // Tap to refresh (ignored while a fetch is already running)
    if (!weatherLoading)
    {
      requestWeatherFetch();
      drawWeatherScreen();
    }
  }

  else if (currentScreen == SCREEN_FLASH)
  {
    // Tap anywhere to exit, restoring whatever brightness was set before.
    setBrightness(preFlashBrightness);
    currentScreen = SCREEN_TOOLS;
    drawToolsScreen();
  }

  else if (currentScreen == SCREEN_SCAN)
  {
    // Tap anywhere to exit, same as Flash.
    currentScreen = SCREEN_TOOLS;
    drawToolsScreen();
  }

  else if (currentScreen == SCREEN_SNAKE)
  {
    handleSnakeTap(x, y);
  }

  else if (currentScreen == SCREEN_MOOD)
  {
    for (int i = 0; i < MOOD_COUNT; i++)
    {
      int itemY = MOOD_LIST_START_Y + i * MOOD_LIST_SPACING;
      if (abs(y - itemY) <= 10)
      {
        selectedMood = i;
        moodResponseIndex = i;

        saveMoodEntry(i);
        drawSaveAnimation(); // blocking ~210ms, fine since finger just lifted

        if (i == 3)
        {
          startBreathingAnimation();
          return;
        }

        moodResponseActive = true;
        moodResponseStart = millis();
        moodResponsePhaseDrawn = false;
        moodResponseUntil = millis() + (i == CHAOS_INDEX ? 2400 : 1500);
        drawMoodResponse();
        return;
      }
    }
  }

  else if (currentScreen == SCREEN_SETTINGS)
  {
    if (settingsSubScreen == SETTINGS_MENU)
    {
      for (int i = 0; i < SETTINGS_COUNT; i++)
      {
        int itemY = LIST_START_Y + i * LIST_SPACING;
        if (abs(y - itemY) <= 18)
        {
          selectedSetting = i;
          switch (i)
          {
          case 0: // DISPLAY (theme + timeout + brightness)
            settingsSubScreen = SETTINGS_DISPLAY;
            selectedTheme = getDisplayTheme();
            screenTimeoutMinutes = getScreenTimeoutMinutes();
            drawDisplayScreen();
            break;
          case 1: // CHANGE PIN
            settingsSubScreen = SETTINGS_PIN_NEW;
            pinNewBuffer = "";
            pinEntryBuffer = "";
            drawChangePinNewScreen();
            break;
          case 2: // SYSTEM
            settingsSubScreen = SETTINGS_SYSTEM;
            selectedSystem = 0;
            drawSystemMenu();
            break;
          }
          return;
        }
      }
    }
    else if (settingsSubScreen == SETTINGS_PIN_NEW || settingsSubScreen == SETTINGS_PIN_CONFIRM)
    {
      handleChangePinTap(x, y);
    }
    else if (settingsSubScreen == SETTINGS_DISPLAY)
    {
      handleDisplaySettingsTap(x, y);
    }
    else if (settingsSubScreen == SETTINGS_SYSTEM_INFO)
    {
      static unsigned long lastSystemInfoTap = 0;
      static int systemInfoTapCount = 0;
      unsigned long now = millis();

      if (now - lastSystemInfoTap > 2000)
        systemInfoTapCount = 0;

      lastSystemInfoTap = now;
      systemInfoTapCount++;
      if (systemInfoTapCount >= 3)
      {
        systemInfoTapCount = 0;
        drawMatrixRainAnimation();
      }
    }
    else if (settingsSubScreen == SETTINGS_SYSTEM)
    {
      for (int i = 0; i < SYSTEM_COUNT; i++)
      {
        int itemY = LIST_START_Y + i * LIST_SPACING;
        if (abs(y - itemY) <= 18)
        {
          selectedSystem = i;
          if (i == 0)
          {
            settingsSubScreen = SETTINGS_SYSTEM_INFO;
            drawSystemInfoScreen();
          }
          else if (i == 1)
          {
            settingsSubScreen = SETTINGS_FACTORY_RESET;
            drawFactoryResetScreen();
          }
          else
          {
            settingsSubScreen = SETTINGS_ABOUT;
            drawAboutScanAnimation();
            drawAboutScreen();
          }
          return;
        }
      }
    }
    else if (settingsSubScreen == SETTINGS_FACTORY_RESET)
    {
      if (y >= 155 && y <= 205 && x < 120)
      {
            factoryResetSettings();
            pinUnlocked = false;
            enteredPin = "";
            currentScreen = SCREEN_PIN;
            drawPinScreen();
      }
      else if (y >= 155 && y <= 205 && x >= 120)
      {
        settingsSubScreen = SETTINGS_SYSTEM;
        drawSystemMenu();
      }
    }
    else if (settingsSubScreen == SETTINGS_SYSTEM_INFO ||
             settingsSubScreen == SETTINGS_ABOUT)
    {
      // System information has no action on a single tap.
    }
  }
  else if (currentScreen == SCREEN_MISSIONS)
  {
    bool done = false;
    if (x >= 45 && x <= 195 && y >= 148 && y <= 184 && completeActiveMission())
    {
      petCelebrateMission();
      done = true;
    }
    drawMissionsScreen(done);
  }
}

// ============================================================
// TOUCH STATE MACHINE — call every loop()
// ============================================================

void processTouch()
{
  static unsigned long lastTouchPoll = 0;
  static unsigned long debounceUntil = 0;
  static bool sleepingTouchDown = false;
  static bool suppressTouchUntilRelease = false;
  unsigned long now = millis();

  if (now - lastTouchPoll < 10)
    return;
  lastTouchPoll = now;

  int tx, ty;
  bool currentlyTouching = readTouch(tx, ty);

  if (displaySleeping)
  {
    if (currentlyTouching && !sleepingTouchDown)
    {
      UiEvent event = {UI_EVENT_WAKE_TOUCH, 0, 0, 0, 0, 0};
      postUiEvent(event, pdMS_TO_TICKS(20));
      suppressTouchUntilRelease = true;
    }
    sleepingTouchDown = currentlyTouching;
    return;
  }

  sleepingTouchDown = false;
  if (suppressTouchUntilRelease)
  {
    if (!currentlyTouching)
      suppressTouchUntilRelease = false;
    return;
  }

  if (currentlyTouching && !touching && now >= debounceUntil && !shakeActive && !moodResponseActive)
  {
    touching = true;
    touchStartX = tx;
    touchStartY = ty;
    lastTouchX = tx;
    lastTouchY = ty;
    touchStartTime = millis();
    lastActivityMillis = millis();
  }

  if (currentlyTouching && touching)
  {
    lastTouchX = tx;
    lastTouchY = ty;

    if (currentScreen == SCREEN_SETTINGS && settingsSubScreen == SETTINGS_DISPLAY &&
        now - touchStartTime >= 600)
    {
      static unsigned long lastRepeat = 0;
      int row = displayRowAt(touchStartY);
      if (row > DISPLAY_ROW_THEME && now - lastRepeat >= 250)
      {
        int dir = (touchStartX < DISPLAY_LEFT_ZONE_X) ? -1 : (touchStartX >= DISPLAY_RIGHT_ZONE_X ? +1 : 0);
        if (dir != 0)
        {
          lastRepeat = now;
          UiEvent event = {UI_EVENT_DISPLAY_HOLD, (int16_t)dir, 0, 0, 0, (int16_t)row};
          postUiEvent(event);
        }
      }
    }
  }

  if (!currentlyTouching && touching)
  {
    touching = false;
    int endX = lastTouchX;
    int endY = lastTouchY;
    int dx = endX - touchStartX;
    int dy = endY - touchStartY;
    unsigned long duration = now - touchStartTime;

    if (abs(dx) <= TAP_DISTANCE && abs(dy) <= TAP_DISTANCE && duration <= TAP_TIME)
    {
      UiEvent event = {UI_EVENT_TOUCH_TAP, (int16_t)endX, (int16_t)endY, 0, 0, 0};
      postUiEvent(event);
    }
    else
    {
      UiEvent event = {UI_EVENT_TOUCH_SWIPE, (int16_t)touchStartX, (int16_t)touchStartY,
               (int16_t)endX, (int16_t)endY, 0};
      postUiEvent(event);
    }

    debounceUntil = now + 100;
  }
}

static void touchTask(void *)
{
  for (;;)
  {
    processTouch();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void startTouchTask()
{
  xTaskCreatePinnedToCore(touchTask, "touch-sensor", 4096, nullptr, 2, nullptr, 1);
}
