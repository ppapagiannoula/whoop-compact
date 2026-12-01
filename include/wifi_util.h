#pragma once
#include <Arduino.h>

// Wi-Fi is only used in short sessions from the net task (net.cpp):
// connect -> do the work -> radio off. Networks come from secrets.h.

enum WifiResult
{
  WRES_OK,
  WRES_NOT_CONFIGURED, // secrets.h still has the placeholder / is empty
  WRES_NOT_FOUND,      // none of the configured networks showed up in a scan
  WRES_AUTH,           // found it, but it refused the password
  WRES_FAILED          // found it, couldn't finish connecting in time
};

// True if secrets.h holds at least one real (non-placeholder) network.
bool wifiConfigured();

// Scans (up to 3 times — an iPhone hotspot often only answers the 2nd scan),
// then joins the strongest known network. Prints what it sees to Serial.
WifiResult wifiConnectKnown(unsigned long timeoutMs);

// Disconnects and powers the radio down (saves battery).
void wifiOff();
