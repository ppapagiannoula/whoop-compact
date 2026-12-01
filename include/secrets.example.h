#pragma once

struct WifiCred
{
  const char *ssid;
  const char *pass;
};

static const WifiCred WIFI_NETWORKS[] = {
    {"YOUR_WIFI_SSID", "YOUR_WIFI_PASSWORD"},
};
static const int WIFI_NETWORK_COUNT = sizeof(WIFI_NETWORKS) / sizeof(WIFI_NETWORKS[0]);
