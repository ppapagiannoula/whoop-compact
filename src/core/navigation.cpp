#include "navigation.h"
#include "display.h"
#include "settings.h"
#include "config.h"

static Screen notificationReturnScreen = SCREEN_HOME;
static Screen invertedReturnScreen = SCREEN_HOME;
static bool orientationInverted = false;

void renderCurrentScreen()
{
  switch (currentScreen)
  {
  case SCREEN_PIN:
    drawPinScreen();
    break;
  case SCREEN_HOME:
    drawHomeScreen();
    break;
  case SCREEN_MENU:
    drawMenuScreen();
    break;
  case SCREEN_TOOLS:
    drawToolsScreen();
    break;
  case SCREEN_TIMER:
    drawTimerScreen();
    break;
  case SCREEN_STOPWATCH:
    drawStopwatchScreen();
    break;
  case SCREEN_FLASH:
    drawFlashScreen();
    break;
  case SCREEN_SCAN:
    drawScanScreen();
    break;
  case SCREEN_SNAKE:
    drawSnakeScreen();
    break;
  case SCREEN_MISSIONS:
    drawMissionsScreen();
    break;
  case SCREEN_WEATHER:
    drawWeatherScreen();
    break;
  case SCREEN_MOOD:
    drawMoodScreen();
    break;
  case SCREEN_MOOD_LOG:
    drawMoodLogScreen();
    break;
  case SCREEN_PHONE:
    drawPhoneScreen();
    break;
  case SCREEN_NOTIFICATION:
    drawNotificationScreen();
    break;
  case SCREEN_UPSIDE_DOWN:
    drawUpsideDownScreen();
    break;
  case SCREEN_BREATHING:
    redrawBreathingAnimation();
    break;
  case SCREEN_SETTINGS:
    switch (settingsSubScreen)
    {
    case SETTINGS_MENU:
      drawSettingsMenu();
      break;
    case SETTINGS_PIN_NEW:
      drawChangePinNewScreen();
      break;
    case SETTINGS_PIN_CONFIRM:
      drawChangePinConfirmScreen();
      break;
    case SETTINGS_DISPLAY:
      drawDisplayScreen();
      break;
    case SETTINGS_SYSTEM:
      drawSystemMenu();
      break;
    case SETTINGS_SYSTEM_INFO:
      drawSystemInfoScreen();
      break;
    case SETTINGS_FACTORY_RESET:
      drawFactoryResetScreen();
      break;
    case SETTINGS_ABOUT:
      drawAboutScreen();
      break;
    }
    break;
  }
}

void navigateTo(Screen screen)
{
  currentScreen = screen;
  renderCurrentScreen();
}

void navigateBack()
{
  if (currentScreen == SCREEN_BREATHING)
  {
    finishBreathingAnimation();
    return;
  }

  if (currentScreen == SCREEN_NOTIFICATION)
  {
    dismissPhoneNotificationAlert();
    return;
  }

  if (currentScreen == SCREEN_SETTINGS && settingsSubScreen != SETTINGS_MENU)
  {
    switch (settingsSubScreen)
    {
    case SETTINGS_SYSTEM_INFO:
    case SETTINGS_FACTORY_RESET:
    case SETTINGS_ABOUT:
      settingsSubScreen = SETTINGS_SYSTEM;
      break;
    case SETTINGS_SYSTEM:
      settingsSubScreen = SETTINGS_MENU;
      break;
    case SETTINGS_PIN_NEW:
    case SETTINGS_PIN_CONFIRM:
      pinNewBuffer = "";
      pinEntryBuffer = "";
      settingsSubScreen = SETTINGS_MENU;
      break;
    case SETTINGS_DISPLAY:
      settingsSubScreen = SETTINGS_MENU;
      break;
    case SETTINGS_MENU:
      break;
    }
    renderCurrentScreen();
    return;
  }

  switch (currentScreen)
  {
  case SCREEN_MENU:
    navigateTo(SCREEN_HOME);
    break;
  case SCREEN_TOOLS:
    navigateTo(SCREEN_MENU);
    break;
  case SCREEN_TIMER:
    timerRunning = false;
    navigateTo(SCREEN_TOOLS);
    break;
  case SCREEN_STOPWATCH:
    stopwatchRunning = false;
    navigateTo(SCREEN_TOOLS);
    break;
  case SCREEN_FLASH:
    setBrightness(preFlashBrightness);
    navigateTo(SCREEN_TOOLS);
    break;
  case SCREEN_SCAN:
    navigateTo(SCREEN_TOOLS);
    break;
  case SCREEN_SNAKE:
    navigateTo(SCREEN_TOOLS);
    break;
  case SCREEN_MISSIONS:
    navigateTo(SCREEN_HOME);
    break;
  case SCREEN_MOOD_LOG:
    moodLogOffset = 0;
    navigateTo(SCREEN_MOOD);
    break;
  case SCREEN_PHONE:
    navigateTo(SCREEN_MENU);
    break;
  case SCREEN_MOOD:
  case SCREEN_WEATHER:
  case SCREEN_SETTINGS:
    navigateTo(SCREEN_MENU);
    break;
  case SCREEN_PIN:
  case SCREEN_HOME:
  case SCREEN_UPSIDE_DOWN:
    break;
  }
}

void showPhoneNotificationAlert()
{
  if (currentScreen != SCREEN_NOTIFICATION)
    notificationReturnScreen = currentScreen;
  currentScreen = SCREEN_NOTIFICATION;
  drawNotificationScreen();
}

void dismissPhoneNotificationAlert()
{
  if (currentScreen != SCREEN_NOTIFICATION)
    return;

  currentScreen = orientationInverted ? SCREEN_UPSIDE_DOWN : notificationReturnScreen;
  if (currentScreen == SCREEN_TIMER && timerFinished)
  {
    timerAlertUntil = millis() + 3000;
    drawTimerAlert();
  }
  else if (moodResponseActive)
  {
    drawMoodResponse();
  }
  else
  {
    renderCurrentScreen();
  }
}

void setUpsideDownAlert(bool inverted)
{
  if (orientationInverted == inverted)
    return;
  orientationInverted = inverted;

  if (inverted)
  {
    if (currentScreen == SCREEN_NOTIFICATION)
      return;
    invertedReturnScreen = currentScreen;
    currentScreen = SCREEN_UPSIDE_DOWN;
    drawUpsideDownScreen();
    return;
  }

  if (currentScreen == SCREEN_UPSIDE_DOWN)
  {
    currentScreen = invertedReturnScreen;
    renderCurrentScreen();
  }
  else if (currentScreen == SCREEN_NOTIFICATION &&
           notificationReturnScreen == SCREEN_UPSIDE_DOWN)
  {
    notificationReturnScreen = invertedReturnScreen;
  }
}
