#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <math.h>

#include "config.h"
#include "globals.h"
#include "display.h"
#include "imu.h"
#include "touch.h"
#include "mood.h"
#include "wifitime.h"
#include "wifi_util.h"
#include "settings.h"
#include "battery.h"
#include "steps.h"
#include "missions.h"
#include "net.h"
#include "navigation.h"
#include "events.h"
#include "weather.h"
#include "phone_notifications.h"
#include "pet.h"

static unsigned long phoneNotificationUntil = 0;

static void processUiEvents()
{
  UiEvent event;
  while (nextUiEvent(event))
  {
    switch (event.type)
    {
    case UI_EVENT_TOUCH_TAP:
      handleTap(event.x1, event.y1);
      break;
    case UI_EVENT_TOUCH_SWIPE:
      handleSwipe(event.x1, event.y1, event.x2, event.y2);
      break;
    case UI_EVENT_SHAKE:
      if (pinUnlocked && !displaySleeping)
      {
        shakeActive = true;
        shakeOverlayUntil = millis() + 1800;
#if PET_ENABLED
        petOnShake();
#endif
        drawShakeReaction(event.value);
      }
      break;
    case UI_EVENT_ORIENTATION:
      if (pinUnlocked && !displaySleeping)
        setUpsideDownAlert(event.value != 0);
      break;
    case UI_EVENT_WAKE_TOUCH:
    case UI_EVENT_WAKE_DOUBLE_TAP:
      if (displaySleeping)
      {
        wakeDisplay();
        lastActivityMillis = millis();
        drawWakeAnimation();
        pinUnlocked = false;
        enteredPin = "";
        currentScreen = SCREEN_PIN;
        wakePinDeadline = millis() + 10000;
        drawPinScreen();
      }
      break;
    case UI_EVENT_WEATHER_READY:
    case UI_EVENT_WEATHER_FAILED:
      if (currentScreen == SCREEN_WEATHER)
        drawWeatherScreen();
      break;
    case UI_EVENT_NET_STATUS:
      if (currentScreen == SCREEN_HOME && !displaySleeping && !lowBatteryShown)
        drawHomeScreen();
      break;
    case UI_EVENT_PHONE_UPDATED:
      if ((currentScreen == SCREEN_PHONE || currentScreen == SCREEN_NOTIFICATION) && !displaySleeping)
      {
        if (currentScreen == SCREEN_NOTIFICATION)
          drawNotificationScreen();
        else
          drawPhoneScreen();
      }
      break;
    case UI_EVENT_PHONE_NOTIFICATION:
      if (pinUnlocked && !displaySleeping && currentScreen != SCREEN_PIN)
      {
        PhoneNotification notification{};
        getLatestPhoneNotification(notification);
        lastActivityMillis = millis();
        showPhoneNotificationAlert();
        phoneNotificationUntil = notification.category == PHONE_CATEGORY_MISSED_CALL
                                     ? 0
                                     : millis() + (notification.category == PHONE_CATEGORY_INCOMING_CALL ? 10000 : 5000);
      }
      break;
    case UI_EVENT_DISPLAY_HOLD:
      handleDisplayHold(event.value, event.x1);
      break;
    case UI_EVENT_WEATHER_REQUEST:
      break;
    }
  }
}

void setup()
{
  Serial.begin(115200);

  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  Wire.setClock(400000);
  delay(300);

  settingsInit(); // sets up backlight PWM and applies the saved brightness
  screenTimeoutMinutes = getScreenTimeoutMinutes();
#if PET_ENABLED
  petInit();
#endif

  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);

  bootAnimation();

  initFramebuffer(); // 16-bit in PSRAM when available, else 8-bit in internal RAM

  batteryInit();
  batteryUpdate(true);
  weatherLoadCache(); // last known weather, so the screen isn't empty offline

  qmi8658Init();
  delay(100);
  stepsInit();
  missionsInit();

  initEventSystem();
  startTouchTask();
  startImuTask();
  startNetTask();
  startPhoneNotifications();
  requestNet(NET_REQ_TIME); // phone hotspot -> NTP -> radio off (no-op if unconfigured)

  drawPinScreen();
  bootTime = millis();
  lastActivityMillis = millis();

  Serial.println("WOOHP COMPACT ONLINE");
}

#if PERF_LOG
// Prints heap/PSRAM numbers and how long the UI thread was busy. "max loop" is the longest
// single loop() pass in the last window = the worst input/animation hitch you could feel.
static unsigned long perfLoopMaxUs = 0;
static unsigned long perfBusyUs = 0;
static unsigned long perfLoops = 0;
static unsigned long perfWindowStart = 0;

static void perfLogTick(unsigned long loopUs)
{
  if (loopUs > perfLoopMaxUs)
    perfLoopMaxUs = loopUs;
  perfBusyUs += loopUs;
  perfLoops++;

  unsigned long now = millis();
  if (perfWindowStart == 0)
  {
    perfWindowStart = now; // first call: start the first window
    perfLoopMaxUs = 0;
    perfBusyUs = 0;
    perfLoops = 0;
    return;
  }
  if (now - perfWindowStart < PERF_LOG_INTERVAL_MS)
    return;
  unsigned long window = now - perfWindowStart;
  Serial.printf("[perf] loops/s=%lu busy=%lu%% max loop=%lu ms | heap free=%u min=%u biggest=%u | psram free=%u\n",
                perfLoops * 1000UL / window,
                perfBusyUs / (window * 10UL),
                perfLoopMaxUs / 1000UL,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  perfWindowStart = now;
  perfLoopMaxUs = 0;
  perfBusyUs = 0;
  perfLoops = 0;
}
#endif

void loop()
{
#if PERF_LOG
  unsigned long loopStartUs = micros();
#endif

  processUiEvents();

  // ANCS data is assembled from BLE fragments with a 150 ms quiet timeout, so checking
  // every 20 ms is plenty (it used to run on every pass of loop()).
  static unsigned long lastPhonePoll = 0;
  if (millis() - lastPhonePoll >= PHONE_POLL_MS)
  {
    lastPhonePoll = millis();
    processPhoneNotifications();
  }
  updateBreathingAnimation();
  updateSnakeGame();

#if PET_ENABLED
  static unsigned long lastPetFrameAt = 0;
  unsigned long now = millis();
  if (now - lastPetFrameAt >= petFrameDelayMs())
  {
    lastPetFrameAt = now;
    petUpdate();
    if (currentScreen == SCREEN_HOME && !displaySleeping && !lowBatteryShown &&
      !shakeActive && !moodResponseActive)
      drawHomeScreen(true); // only BLIP moves between clock ticks -> push just his rows
  }
#endif

  if (currentScreen == SCREEN_NOTIFICATION && phoneNotificationUntil != 0 &&
      millis() >= phoneNotificationUntil)
  {
    phoneNotificationUntil = 0;
    dismissPhoneNotificationAlert();
  }

  if (wakePinDeadline > 0 && millis() > wakePinDeadline && currentScreen == SCREEN_PIN)
  {
    wakePinDeadline = 0;
    sleepDisplay();
    drawSleepScreen(0);
  }

  // ---- PIN LOCKOUT COUNTDOWN ----
  if (pinLockoutUntil > 0 && currentScreen == SCREEN_PIN && !displaySleeping)
  {
    static unsigned long lastLockDraw = 0;
    unsigned long now = millis();
    if (now >= pinLockoutUntil)
    {
      pinLockoutUntil = 0;
      enteredPin = "";
      drawPinScreen();
    }
    else if (now - lastLockDraw >= 500)
    {
      lastLockDraw = now;
      drawPinLockout((int)((pinLockoutUntil - now + 999) / 1000));
    }
  }

  // ---- BATTERY ----
  if (HAS_BATTERY)
  {
    batteryUpdate();
    static bool lowWarned = false;
    // Only interrupt when idle on Home; the Home battery bar turns red anyway.
    if (isBatteryCritical() && !lowWarned && pinUnlocked && !displaySleeping &&
        currentScreen == SCREEN_HOME)
    {
      lowWarned = true;
      lowBatteryShown = true; // dismissed with a tap (touch.cpp)
      drawLowBatteryScreen();
    }
    else if (!isBatteryLow())
    {
      lowWarned = false; // re-arm after charging
    }
  }

  // ---- CLOCK RETRY (hotspot was off / not visible at boot) ----
  if (!wifiTimeSynced && pinUnlocked && wifiConfigured())
  {
    static unsigned long lastTimeRetry = 0;
    if (millis() - lastTimeRetry >= 45000UL)
    {
      lastTimeRetry = millis();
      requestNet(NET_REQ_TIME);
    }
  }

  // ---- CLOCK ----
  if (millis() - lastTick >= 1000 && !shakeActive && !moodResponseActive && pinUnlocked)
  {
    lastTick = millis();
    updateClockFromRTC();

    // The Home clock shows HH:MM only, so a full redraw is needed once a minute (the
    // pet animation keeps BLIP moving by itself, see above). The date line changes with
    // the minute too. Redraw when the minute changes.
    static int lastHomeMinute = -1;
    int homeMinute = hh * 60 + mm + (wifiTimeSynced ? 100000 : 0); // "synced" flips --:-- to the time
    if (currentScreen == SCREEN_HOME && !displaySleeping && !lowBatteryShown &&
        homeMinute != lastHomeMinute)
    {
      lastHomeMinute = homeMinute;
      drawHomeScreen();
    }
    else if (currentScreen != SCREEN_HOME)
    {
      lastHomeMinute = -1; // force a fresh draw when we come back
    }
  }

  // ---- DISPLAY SLEEP ----
  if (pinUnlocked && currentScreen != SCREEN_PIN && !displaySleeping)
  {
    int timeoutMinutes = getScreenTimeoutMinutes();
    if (timeoutMinutes > 0 && millis() - lastActivityMillis > (unsigned long)timeoutMinutes * 60UL * 1000UL)
    {
      sleepDisplay();
      drawSleepScreen(0);
    }
  }

  // Keep the low-brightness sleep state alive without running normal screen
  // animations while the display is asleep.
  if (displaySleeping)
  {
    static unsigned long lastSleepFrame = 0;
    static int sleepFrame = 0;
    if (!sleepBacklightOff && SLEEP_BACKLIGHT_OFF_AFTER_MS > 0 &&
        millis() - sleepStartedMillis >= SLEEP_BACKLIGHT_OFF_AFTER_MS)
    {
      sleepBacklightOffNow(); // on battery: stop the biggest power drain
    }
    if (!sleepBacklightOff && millis() - lastSleepFrame >= 300)
    {
      lastSleepFrame = millis();
      drawSleepScreen(sleepFrame++);
    }
  }

  // ---- WEATHER ICON ANIMATION ----
  weatherAnimTick();

  // ---- TIMER ----
  if (timerRunning)
  {
    unsigned long elapsed = millis() - timerStartTime;
    if (elapsed >= timerDuration && !timerFinished)
    {
      timerFinished = true;
      timerAlertUntil = millis() + 3000; // Show alert for 3 seconds
      if (currentScreen != SCREEN_NOTIFICATION)
        drawTimerAlert();
    }
    else if (timerFinished && millis() > timerAlertUntil && currentScreen != SCREEN_NOTIFICATION)
    {
      timerFinished = false;
      timerRunning = false;
      drawTimerScreen();
    }
    else if (currentScreen == SCREEN_TIMER && !timerFinished && !displaySleeping)
    {
      // Redraw only when what is on screen changes: the seconds digit or a ring tick.
      static unsigned long lastTimerCheck = 0;
      static long lastTimerSecond = -1;
      static long lastTimerLit = -1;
      if (millis() - lastTimerCheck >= TIMER_POLL_MS)
      {
        lastTimerCheck = millis();
        unsigned long remaining = (elapsed < timerDuration) ? (timerDuration - elapsed) : 0;
        long second = (long)(remaining / 1000);
        long lit = timerDuration > 0 ? (long)((remaining * 60UL + timerDuration - 1) / timerDuration) : 0;
        if (second != lastTimerSecond || lit != lastTimerLit)
        {
          lastTimerSecond = second;
          lastTimerLit = lit;
          drawTimerScreen();
        }
      }
    }
  }

  // ---- STOPWATCH ----
  if (stopwatchRunning && currentScreen == SCREEN_STOPWATCH && !displaySleeping)
  {
    static unsigned long lastStopwatchRedraw = 0;
    if (millis() - lastStopwatchRedraw >= STOPWATCH_FRAME_MS)
    { // ~12 fps: the hundredths digits are unreadable faster than that anyway
      lastStopwatchRedraw = millis();
      drawStopwatchScreen();
    }
  }

  // ---- SPY SCANNER ----
  if (currentScreen == SCREEN_SCAN && !displaySleeping)
  {
    static unsigned long lastScanTick = 0;
    if (millis() - lastScanTick >= 40) // ~25fps sweep
    {
      lastScanTick = millis();

      scanAngle += 6;
      if (scanAngle >= 360)
        scanAngle -= 360;

      // Expire old blips so their slots free up for new ones
      unsigned long now = millis();
      for (int i = 0; i < SCAN_MAX_BLIPS; i++)
      {
        if (scanBlipActive[i] && now - scanBlipTime[i] >= 1500)
          scanBlipActive[i] = false;
      }

      // Occasionally spawn a new blip somewhere inside the radar field
      if (random(100) < 4)
      {
        for (int i = 0; i < SCAN_MAX_BLIPS; i++)
        {
          if (!scanBlipActive[i])
          {
            float ang = random(0, 360) * PI / 180.0;
            float rad = random(10, SCAN_RADIUS - 6);
            scanBlipX[i] = SCAN_CENTER_X + (int)(cos(ang) * rad);
            scanBlipY[i] = SCAN_CENTER_Y + (int)(sin(ang) * rad);
            scanBlipTime[i] = now;
            scanBlipActive[i] = true;
            break;
          }
        }
      }

      drawScanScreen(true); // only the radar area changes
    }
  }

  // ---- UI EVENT COMPLETION ----
  if (shakeActive && millis() > shakeOverlayUntil)
  {
    shakeActive = false;
    shakeEnergy = 0;
    shakeCooldownUntil = millis() + 500;
    renderCurrentScreen();
  }

  // ---- MOOD RESPONSE ----
  if (moodResponseActive)
  {
    // CHAOS has a 2-stage animation; redraw once when crossing into stage 2
    bool isChaos = (moodResponseIndex == CHAOS_INDEX);
    unsigned long elapsed = millis() - moodResponseStart;
    if (isChaos && elapsed >= 1200 && !moodResponsePhaseDrawn)
    {
      moodResponsePhaseDrawn = true;
      drawMoodResponse();
    }

    if (millis() > moodResponseUntil)
    {
      moodResponseActive = false;
      drawMoodScreen(); // back to the mood list
    }
  }

#if PERF_LOG
  perfLogTick(micros() - loopStartUs);
#endif

  // Nothing left to do this pass: sleep instead of spinning at 100% CPU. Touch, IMU and
  // Wi-Fi/BLE run in their own tasks and keep going; this only lets the idle task run.
  delay(LOOP_IDLE_DELAY_MS);
}
