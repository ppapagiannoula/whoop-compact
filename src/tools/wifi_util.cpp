#include "wifi_util.h"
#include <WiFi.h>
#include <string.h>
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

static bool isUsable(const WifiCred &c)
{
  if (c.ssid == nullptr || c.ssid[0] == '\0')
    return false;
  if (strncmp(c.ssid, "YOUR_", 5) == 0) // untouched template value
    return false;
  return true;
}

bool wifiConfigured()
{
  for (int i = 0; i < WIFI_NETWORK_COUNT; i++)
  {
    if (isUsable(WIFI_NETWORKS[i]))
      return true;
  }
  return false;
}

static int scanForKnown()
{
  int n = WiFi.scanNetworks(false, true); // include hidden
  Serial.printf("[wifi] scan found %d networks\n", n);

  int best = -1;
  int bestRssi = -1000;
  for (int i = 0; i < n; i++)
  {
    String found = WiFi.SSID(i);
    Serial.printf("[wifi]   '%s' (%d dBm)\n", found.c_str(), (int)WiFi.RSSI(i));
    for (int k = 0; k < WIFI_NETWORK_COUNT; k++)
    {
      if (isUsable(WIFI_NETWORKS[k]) && found == WIFI_NETWORKS[k].ssid && WiFi.RSSI(i) > bestRssi)
      {
        best = k;
        bestRssi = WiFi.RSSI(i);
      }
    }
  }
  WiFi.scanDelete();
  return best;
}

WifiResult wifiConnectKnown(unsigned long timeoutMs)
{
  if (!wifiConfigured())
    return WRES_NOT_CONFIGURED;

  if (WiFi.status() == WL_CONNECTED)
    return WRES_OK;

  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(100);

  int pick = -1;
  for (int attempt = 0; attempt < 3 && pick < 0; attempt++)
  {
    pick = scanForKnown();
    if (pick < 0)
      delay(800);
  }
  if (pick < 0)
  {
    Serial.println("[wifi] configured network not found");
    return WRES_NOT_FOUND;
  }

  Serial.printf("[wifi] joining '%s'\n", WIFI_NETWORKS[pick].ssid);
  WiFi.begin(WIFI_NETWORKS[pick].ssid, WIFI_NETWORKS[pick].pass);

  unsigned long start = millis();
  while (millis() - start < timeoutMs)
  {
    wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED)
    {
      Serial.printf("[wifi] connected, IP %s\n", WiFi.localIP().toString().c_str());
      return WRES_OK;
    }
    if (st == WL_CONNECT_FAILED)
    {
      Serial.println("[wifi] refused (wrong password?)");
      return WRES_AUTH;
    }
    delay(200);
  }
  Serial.println("[wifi] connect timed out");
  return WRES_FAILED;
}

void wifiOff()
{
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}
