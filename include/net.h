#pragma once
#include <Arduino.h>

#define NET_REQ_WEATHER 0x01
#define NET_REQ_TIME    0x02

enum NetStatus
{
  NET_IDLE,           // never tried yet
  NET_CONNECTING,
  NET_OK,
  NET_NOT_CONFIGURED, // edit include/secrets.h
  NET_NOT_FOUND,      // hotspot not visible
  NET_BAD_PASSWORD,
  NET_CONNECT_FAILED,
  NET_NTP_FAILED      // joined Wi-Fi but couldn't get the time
};

extern volatile NetStatus netStatus;

const char *netStatusText();

void startNetTask();
void requestNet(uint8_t what);
