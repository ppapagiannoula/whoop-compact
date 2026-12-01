#include "events.h"

QueueHandle_t uiEventQueue = nullptr;
SemaphoreHandle_t i2cMutex = nullptr;

void initEventSystem()
{
  uiEventQueue = xQueueCreate(24, sizeof(UiEvent));
  i2cMutex = xSemaphoreCreateMutex();
}

bool postUiEvent(const UiEvent &event, TickType_t wait)
{
  return uiEventQueue != nullptr && xQueueSend(uiEventQueue, &event, wait) == pdPASS;
}

bool nextUiEvent(UiEvent &event)
{
  return uiEventQueue != nullptr && xQueueReceive(uiEventQueue, &event, 0) == pdPASS;
}
