#include "net.h"
#include "wifi_util.h"
#include "wifitime.h"
#include "weather.h"
#include "events.h"
#include "globals.h"

static QueueHandle_t netQueue = nullptr;
volatile NetStatus netStatus = NET_IDLE;

const char *netStatusText()
{
  switch (netStatus)
  {
  case NET_CONNECTING:
    return "CONNECTING...";
  case NET_NOT_CONFIGURED:
    return "SET WI-FI IN secrets.h";
  case NET_NOT_FOUND:
    return "HOTSPOT NOT FOUND";
  case NET_BAD_PASSWORD:
    return "WRONG HOTSPOT PASSWORD";
  case NET_CONNECT_FAILED:
    return "WI-FI CONNECT FAILED";
  case NET_NTP_FAILED:
    return "NO TIME FROM INTERNET";
  default:
    return "";
  }
}

// Re-sync the clock on any session if the last sync is older than this.
static const unsigned long TIME_RESYNC_MS = 6UL * 60UL * 60UL * 1000UL;

// Tell the UI task the status changed so Home can redraw its status line.
static void postRedrawIfHome()
{
  UiEvent event = {UI_EVENT_NET_STATUS, 0, 0, 0, 0, 0};
  postUiEvent(event);
}

static void netTask(void *)
{
  uint8_t req;
  for (;;)
  {
    if (xQueueReceive(netQueue, &req, portMAX_DELAY) != pdPASS)
      continue;

    // Merge anything else that queued up while we were waiting.
    uint8_t pending = req;
    while (xQueueReceive(netQueue, &req, 0) == pdPASS)
      pending |= req;

    bool wantWeather = (pending & NET_REQ_WEATHER) != 0;
    bool wantTime = (pending & NET_REQ_TIME) != 0 ||
                    (wantWeather && timeSinceLastSyncMs() > TIME_RESYNC_MS);

    netStatus = NET_CONNECTING;
    WifiResult res = wifiConnectKnown(15000);
    bool weatherOk = false;

    if (res == WRES_OK)
    {
      netStatus = NET_OK;
      if (wantTime && !syncTimeFromNtp()) // time first, so the weather stamp is right
        netStatus = NET_NTP_FAILED;
      if (wantWeather)
        weatherOk = fetchWeatherData();
    }
    else
    {
      netStatus = (res == WRES_NOT_CONFIGURED) ? NET_NOT_CONFIGURED
                  : (res == WRES_NOT_FOUND)    ? NET_NOT_FOUND
                  : (res == WRES_AUTH)         ? NET_BAD_PASSWORD
                                               : NET_CONNECT_FAILED;
    }
    wifiOff();
    if (wantTime || wantWeather)
      postRedrawIfHome();

    if (wantWeather)
    {
      weatherFetchFailed = !weatherOk;
      weatherLoading = false;
      UiEvent event = {weatherOk ? UI_EVENT_WEATHER_READY : UI_EVENT_WEATHER_FAILED,
                       0, 0, 0, 0, 0};
      postUiEvent(event);
    }
  }
}

void startNetTask()
{
  netQueue = xQueueCreate(4, sizeof(uint8_t));
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0);
}

void requestNet(uint8_t what)
{
  if (netQueue == nullptr)
    return;
  xQueueSend(netQueue, &what, 0);
}
