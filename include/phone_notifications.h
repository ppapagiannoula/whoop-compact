#pragma once

#include <stdint.h>

static constexpr uint8_t PHONE_CATEGORY_INCOMING_CALL = 1;
static constexpr uint8_t PHONE_CATEGORY_MISSED_CALL = 2;
static constexpr int PHONE_NOTIFICATION_HISTORY_SIZE = 6;
static constexpr int PHONE_NOTIFICATION_PAGE_SIZE = 3;

enum PhoneLinkState : uint8_t
{
  PHONE_BLE_DISABLED,
  PHONE_ADVERTISING,
  PHONE_CONNECTED,
  PHONE_READY
};

struct PhoneNotification
{
  char source[40];
  char title[64];
  char subtitle[64];
  char message[192];
  uint8_t category;
  uint32_t uid;
  bool available;
};

void startPhoneNotifications();
void processPhoneNotifications();
PhoneLinkState getPhoneLinkState();
void getLatestPhoneNotification(PhoneNotification &notification);
int getPhoneNotificationCount();
void getPhoneNotificationAt(int index, PhoneNotification &notification);
int getPhoneNotificationOffset();
void scrollPhoneNotifications(int pages);
void clearPhoneNotifications();