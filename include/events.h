#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

enum UiEventType : uint8_t
{
  UI_EVENT_TOUCH_TAP,
  UI_EVENT_TOUCH_SWIPE,
  UI_EVENT_SHAKE,
  UI_EVENT_WAKE_TOUCH,
  UI_EVENT_WAKE_DOUBLE_TAP,
  UI_EVENT_WEATHER_REQUEST,
  UI_EVENT_WEATHER_READY,
  UI_EVENT_WEATHER_FAILED,
  UI_EVENT_NET_STATUS,
  UI_EVENT_DISPLAY_HOLD,
  UI_EVENT_PHONE_UPDATED,
  UI_EVENT_PHONE_NOTIFICATION,
  UI_EVENT_ORIENTATION
};

struct UiEvent
{
  UiEventType type;
  int16_t x1;
  int16_t y1;
  int16_t x2;
  int16_t y2;
  int16_t value;
};

extern QueueHandle_t uiEventQueue;
extern SemaphoreHandle_t i2cMutex;

void initEventSystem();
bool postUiEvent(const UiEvent &event, TickType_t wait = 0);
bool nextUiEvent(UiEvent &event);
