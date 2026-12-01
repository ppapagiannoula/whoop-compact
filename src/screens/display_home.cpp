#include "display.h"
#include "globals.h"
#include "config.h"
#include "battery.h"
#include "wifitime.h"
#include "net.h"
#include "pet.h"
#include "missions.h"

static void drawWishStar(int x, int y, int radius, uint16_t color)
{
  sprite.drawLine(x - radius, y, x + radius, y, color);
  sprite.drawLine(x, y - radius, x, y + radius, color);
  sprite.drawLine(x - radius / 2, y - radius / 2,
                  x + radius / 2, y + radius / 2, color);
  sprite.drawLine(x + radius / 2, y - radius / 2,
                  x - radius / 2, y + radius / 2, color);
  sprite.fillCircle(x, y, 1, color);
}

// ============================================================
// HOME SCREEN
// ============================================================

void drawHomeScreen(bool petFrameOnly)
{
  static uint32_t bandToken = 0;
  bool wiped = clearScreen();

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString("WOOHP SYSTEM", 120, 26);
  if (getActiveMission() != nullptr)
    sprite.fillCircle(166, 26, 2, COL_PINK); // a task is waiting: swipe left (or tap the header)

  char timeBuffer[6];
  if (wifiTimeSynced)
    sprintf(timeBuffer, "%02d:%02d", hh, mm);
  else
    sprintf(timeBuffer, "--:--"); // not synced yet (turn on the phone hotspot)
  sprite.setTextColor(COL_TEXT, COL_BG);
  sprite.setTextSize(4);
  sprite.drawString(timeBuffer, 120, 105);

  char dateBuffer[12];
  sprintf(dateBuffer, "%02d/%02d/%04d", day, month, year);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.setTextSize(1);
  if (wifiTimeSynced)
    sprite.drawString(dateBuffer, 120, 128);
  else
  {
    // Not synced: say why, and that a tap retries (see touch.cpp)
    const char *why = netStatusText();
    sprite.setTextColor(netStatus == NET_CONNECTING ? COL_CHROME : (uint16_t)TFT_RED, COL_BG);
    sprite.drawString(why[0] ? why : "TAP TIME TO SYNC", 120, 128);
  }

  sprite.setTextColor(COL_PINK, COL_BG);
  sprite.setTextSize(1);
  if (wifiTimeSynced && hh == mm)
  {
    sprite.drawString("MAKE A WISH", 120, 148);
    drawWishStar(73, 148, 5, COL_PINK);
    drawWishStar(167, 148, 5, COL_PINK);
    drawWishStar(91, 132, 3, COL_CHROME);
    drawWishStar(149, 132, 3, COL_CHROME);
  }
  else
  {
#if PET_ENABLED
    drawPet(); // BLIP wanders here (pet.cpp)
#else
    sprite.drawString("AGENT READY", 104, 148);
    drawHeart(158, 148, (ss % 2) ? 14 : 10, COL_PINK);
#endif
  }

  if (isBatteryAvailable() && getBatteryPercent() >= 0)
  {
    int pct = getBatteryPercent();
    bool chg = isBatteryCharging();
    uint16_t barColor = (pct <= BAT_LOW_PERCENT && !chg) ? (uint16_t)TFT_RED : COL_PINK;

    sprite.setTextDatum(MC_DATUM);
    sprite.drawRect(70, 170, 80, 12, COL_CHROME);
    sprite.fillRect(150, 173, 3, 6, COL_CHROME); // battery nub
    sprite.fillRect(72, 172, (76 * pct) / 100, 8, barColor);

    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString(String(pct) + "%", 180, 176);
    if (chg)
      sprite.drawString("CHG", 180, 192);
  }
  else
  {
    sprite.setTextDatum(MC_DATUM);
    sprite.drawRect(70, 170, 80, 12, COL_CHROME);
    sprite.fillRect(72, 172, 76, 8, COL_CHROME);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("100%", 180, 176);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("USB POWER", 120, 192);
  }

  // The whole frame is redrawn in memory (cheap), but between clock ticks only BLIP's rows
  // differ from what is already on the glass, so only those are sent over SPI.
  bool bandOk = bandPushAllowed(bandToken, wiped);
  if (petFrameOnly && bandOk)
    pushSpriteRows(HOME_PET_BAND_Y0, HOME_PET_BAND_Y1);
  else
    sprite.pushSprite(0, 0);
}

// ============================================================
// MENU SCREEN
// ============================================================

void drawMenuScreen()
{
  clearScreen();
  drawTopTitle("MENU");

  drawSelectableList(menuItems, MENU_COUNT, selectedMenu, LIST_START_Y, LIST_SPACING);

  sprite.pushSprite(0, 0);
}

// ============================================================
// SECTION (PLACEHOLDER) SCREEN
// ============================================================

void drawSectionScreen(const char *title)
{
  clearScreen();
  drawTopTitle(title);

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextColor(COL_PINK, COL_BG);
  sprite.setTextSize(2);
  sprite.drawString(title, 120, 105);

  sprite.setTextSize(1);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString("COMING SOON", 120, 135);

  sprite.pushSprite(0, 0);
}

// ============================================================
// EASTER EGG — tap the "<3" on Home five times
// ============================================================

void drawHeartRain()
{
  const int count = 14;
  int hx[count], hy[count], hs[count], hv[count];
  for (int i = 0; i < count; i++)
  {
    hx[i] = random(40, 200);
    hy[i] = random(-120, 20);
    hs[i] = random(8, 18);
    hv[i] = random(4, 9);
  }

  for (int frame = 0; frame < 32; frame++)
  {
    clearScreen();
    for (int i = 0; i < count; i++)
    {
      int dx = hx[i] - 120, dy = hy[i] - 120;
      if (dx * dx + dy * dy < 112 * 112) // keep inside the round bezel
        drawHeart(hx[i], hy[i], hs[i], (i % 2) ? COL_PINK : COL_CHROME);
      hy[i] += hv[i];
    }
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_TEXT, COL_BG);
    sprite.drawString("AGENT EVI APPROVES", 120, 120);
    sprite.pushSprite(0, 0);
    delay(40);
  }
}

// ============================================================
// LOW BATTERY (shown once at the critical level)
// ============================================================

void drawLowBatteryScreen()
{
  clearScreen();
  drawTopTitle("WARNING");

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(2);
  sprite.setTextColor(TFT_RED, COL_BG);
  sprite.drawString("LOW POWER", 120, 100);

  sprite.setTextSize(1);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString(String(getBatteryPercent()) + "% LEFT", 120, 135);
  sprite.setTextColor(COL_DIM, COL_BG);
  sprite.drawString("CHARGE SOON, AGENT", 120, 158);
  sprite.drawString("TAP TO DISMISS", 120, 185);

  sprite.pushSprite(0, 0);
}
