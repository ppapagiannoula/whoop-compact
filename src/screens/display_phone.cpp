#include "display.h"
#include "globals.h"
#include "phone_notifications.h"

#include <cstring>

static void drawWrappedText(const char *text, int y, uint16_t color, int maxLines)
{
  const int maxChars = 28;
  int length = strlen(text);
  int offset = 0;
  int line = 0;

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(color, COL_BG);

  while (offset < length && line < maxLines)
  {
    int end = min(offset + maxChars, length);
    if (end < length)
    {
      int breakAt = end;
      while (breakAt > offset && text[breakAt] != ' ')
        breakAt--;
      if (breakAt > offset)
        end = breakAt;
    }

    char lineText[maxChars + 1] = {};
    int lineLength = end - offset;
    memcpy(lineText, text + offset, lineLength);
    sprite.drawString(lineText, 120, y + line * 12);
    line++;
    offset = end;
    while (offset < length && text[offset] == ' ')
      offset++;
  }
}

void drawPhoneScreen()
{
  clearScreen();
  drawTopTitle("PHONE");

  PhoneLinkState state = getPhoneLinkState();
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  if (state == PHONE_ADVERTISING)
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("WAITING FOR IPHONE", 120, 72);
  }
  else if (state == PHONE_CONNECTED)
  {
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("IPHONE LINKED", 120, 72);
  }
  else if (state == PHONE_READY)
  {
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("NOTIFICATIONS READY", 120, 72);
  }
  else
  {
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("BLUETOOTH UNAVAILABLE", 120, 72);
  }

  int count = getPhoneNotificationCount();
  int offset = getPhoneNotificationOffset();
  if (count == 0)
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(state == PHONE_CONNECTED ? "ALLOW NOTIFICATION ACCESS" : "NO NOTIFICATIONS YET", 120, 126);
  }
  else
  {
    int visibleCount = min(PHONE_NOTIFICATION_PAGE_SIZE, count - offset);
    for (int i = 0; i < visibleCount; i++)
    {
      PhoneNotification notification{};
      getPhoneNotificationAt(i, notification);
      int y = 82 + i * 36;

      const char *source = notification.category == PHONE_CATEGORY_INCOMING_CALL ? "INCOMING CALL"
                           : notification.category == PHONE_CATEGORY_MISSED_CALL ? "MISSED CALL"
                           : notification.source[0] != '\0' ? notification.source
                                                               : "IPHONE APP";
      sprite.setTextColor(COL_PINK, COL_BG);
      drawWrappedText(source, y, COL_PINK, 1);

      const char *title = notification.title[0] != '\0' ? notification.title : notification.subtitle;
      sprite.setTextColor(COL_TEXT, COL_BG);
      drawWrappedText(title, y + 10, COL_TEXT, 1);
      drawWrappedText(notification.message, y + 20, COL_CHROME, 1);
    }

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("CLEAR LIST", 68, 195);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(String(offset / PHONE_NOTIFICATION_PAGE_SIZE + 1) + "/" +
                          String((count + PHONE_NOTIFICATION_PAGE_SIZE - 1) / PHONE_NOTIFICATION_PAGE_SIZE),
                      170, 195);
    if (count > PHONE_NOTIFICATION_PAGE_SIZE)
      sprite.drawString("SWIPE UP/DOWN", 120, 210);
  }

  if (count <= PHONE_NOTIFICATION_PAGE_SIZE)
  {
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("SWIPE RIGHT: BACK", 120, 205);
  }
  sprite.pushSprite(0, 0);
}

void drawNotificationScreen()
{
  PhoneNotification notification{};
  getLatestPhoneNotification(notification);

  clearScreen();
  drawTopTitle("IPHONE ALERT");

  if (notification.available)
  {
    const char *source = notification.category == PHONE_CATEGORY_INCOMING_CALL ? "INCOMING CALL"
                         : notification.category == PHONE_CATEGORY_MISSED_CALL ? "MISSED CALL"
                         : notification.source[0] != '\0' ? notification.source
                                                             : "IPHONE APP";
    drawWrappedText(source, 72, COL_CHROME, 1);
    drawWrappedText(notification.title, 84, COL_PINK, 2);
    drawWrappedText(notification.subtitle, 111, COL_CHROME, 2);
    drawWrappedText(notification.message, 137, COL_TEXT, 4);
  }
  else
  {
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("IPHONE ALERT", 120, 120);
  }

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.drawString("TAP OR SWIPE TO DISMISS", 120, 205);
  sprite.pushSprite(0, 0);
}

void drawUpsideDownScreen()
{
  clearScreen();
  drawTopTitle("ORIENTATION ALERT");

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(2);
  sprite.setTextColor(COL_PINK, COL_BG);
  sprite.drawString("WHY ARE YOU", 120, 106);
  sprite.drawString("UPSIDE DOWN?", 120, 134);

  sprite.setTextSize(1);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.drawString("TURN THE WATCH UPRIGHT", 120, 172);
  sprite.pushSprite(0, 0);
}