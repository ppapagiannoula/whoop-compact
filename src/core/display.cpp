#include "display.h"
#include "globals.h"
#include "config.h"
#include "mood.h"
#include <time.h>

// ============================================================
// SHARED HELPERS
// ============================================================

static bool g_framebufferInPsram = false;
static uint32_t g_frameEpoch = 0;   // bumped by every clearScreen(): "a frame was started"

bool framebufferInPsram() { return g_framebufferInPsram; }

void initFramebuffer()
{
#if PSRAM_FRAMEBUFFER
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0)
  {
    sprite.setColorDepth(16);
    // TFT_eSPI makes the buffer in internal RAM first (setup() is early, so it fits) ...
    if (sprite.createSprite(240, 240) != nullptr)
    {
      // ... then it is moved to PSRAM, which frees the 115 KB again.
      if (sprite.moveToPsram())
      {
        g_framebufferInPsram = true;
        Serial.println("[mem] framebuffer: 16-bit, 240x240, in PSRAM");
        return;
      }
      sprite.deleteSprite();
    }
    Serial.println("[mem] PSRAM present but unusable for the framebuffer, using 8-bit internal");
  }
  else
  {
    Serial.println("[mem] no PSRAM detected, framebuffer: 8-bit in internal RAM");
  }
#endif
  sprite.deleteSprite();
  sprite.setColorDepth(8);
  sprite.createSprite(240, 240);
}

bool bandPushAllowed(uint32_t &token, bool wiped)
{
  // OK only if: this caller drew the previous frame (token), nothing else started a frame
  // since (epoch is exactly one ahead), and no wipe left the glass half-cleared.
  bool ok = (token != 0) && !wiped && (g_frameEpoch == token + 1);
  token = g_frameEpoch;
  return ok;
}

void pushSpriteRows(int y0, int y1)
{
  if (y0 < 0)
    y0 = 0;
  if (y1 > 240)
    y1 = 240;
  if (y1 <= y0)
    return;
  sprite.pushSprite(0, y0, 0, y0, 240, y1 - y0);
}

bool clearScreen()
{
  static bool hasRenderedState = false;
  static Screen lastScreen;
  static SettingsSubScreen lastSettingsSubScreen;

  bool stateChanged = hasRenderedState &&
                      (lastScreen != currentScreen ||
                       (currentScreen == SCREEN_SETTINGS &&
                        lastSettingsSubScreen != settingsSubScreen));
  lastScreen = currentScreen;
  lastSettingsSubScreen = settingsSubScreen;
  hasRenderedState = true;

  if (stateChanged)
  {
    // Fast horizontal wipe with sparse glitch bars. This runs only when the
    // logical screen changes. The SPI writes themselves are the "animation" -
    // no delay() so touch/BLE/Wi-Fi handling is never held up.
    for (int x = 0; x < 240; x += 24)
    {
      tft.fillRect(x, 0, 12, 240, COL_BG);
      if (x % 48 == 0)
        tft.drawFastHLine(random(0, 180), random(35, 205), random(20, 60), COL_PINK);
#if SCREEN_WIPE_STEP_MS > 0
      delay(SCREEN_WIPE_STEP_MS);
#endif
    }
    tft.fillScreen(COL_BG);
  }

  g_frameEpoch++;

  sprite.fillSprite(COL_BG);
  sprite.setTextDatum(MC_DATUM);
  return stateChanged;
}

void drawTopTitle(const char *title)
{
  // Centered and pulled down from the very top, since the round screen
  // curves away sharply near the top-left/top-right corners — text placed
  // there (even in-bounds on paper) ends up outside the visible circle.
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString("WOOHP", 120, 30);

  sprite.setTextColor(COL_PINK, COL_BG);
  sprite.drawString(title, 120, 48);

  sprite.drawLine(35, 62, 205, 62, COL_DIM);
}

// Small heart shape, used by the mood-save animation
void drawHeart(int x, int y, int size, uint16_t color)
{
  int r = size / 2;
  sprite.fillCircle(x - r / 2, y - r / 3, r / 2 + 1, color);
  sprite.fillCircle(x + r / 2, y - r / 3, r / 2 + 1, color);
  sprite.fillTriangle(x - r - 1, y - r / 4, x + r + 1, y - r / 4, x, y + r, color);
}

// Triangle chevron pointing in any direction
// direction: 0=left, 1=right, 2=up, 3=down
void drawChevron(int x, int y, int direction, uint16_t color)
{
  if (direction == 0) // left
  {
    sprite.fillTriangle(x, y - 8, x, y + 8, x - 10, y, color);
  }
  else if (direction == 1) // right
  {
    sprite.fillTriangle(x, y - 8, x, y + 8, x + 10, y, color);
  }
  else if (direction == 2) // up
  {
    sprite.fillTriangle(x - 8, y, x + 8, y, x, y - 10, color);
  }
  else if (direction == 3) // down
  {
    sprite.fillTriangle(x - 8, y, x + 8, y, x, y + 10, color);
  }
}

// ============================================================
// SHARED NAVIGATION UI
// See display.h for when to use each of these.
// ============================================================
void drawSelectableList(const char* const items[], int count, int selectedIndex, int startY, int spacing)
{
  sprite.setTextDatum(TL_DATUM);

  for (int i = 0; i < count; i++)
  {
    int y = startY + i * spacing;

    if (i == selectedIndex)
    {
      sprite.setTextColor(COL_PINK, COL_BG);
      sprite.drawString(">", LIST_SELECTOR_X, y);
      sprite.setTextColor(COL_TEXT, COL_BG);
    }
    else
    {
      sprite.setTextColor(COL_DIM, COL_BG);
    }

    sprite.drawString(items[i], LIST_ITEM_X, y);
  }

  sprite.setTextDatum(MC_DATUM);
}

void drawBackChevron(int y)
{
  drawChevron(BACK_CHEVRON_X, y, 1, COL_DIM);
}

void drawBackHintText(int y)
{
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(COL_DIM, COL_BG);
}

void drawDegreeValue(int value, int x, int y, uint8_t textSize, uint16_t color)
{
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", value);

  sprite.setTextSize(textSize);
  sprite.setTextColor(color, COL_BG);

  int numW = sprite.textWidth(buf);
  int fh = sprite.fontHeight();
  int r = 1 + textSize;   
  int gap = 1 + textSize;

  int totalW = numW + gap + r * 2;
  int startX = x - totalW / 2;

  sprite.setTextDatum(ML_DATUM);
  sprite.drawString(buf, startX, y);

  int cx = startX + numW + gap + r;
  int cy = y - fh / 2 + r;
  sprite.drawCircle(cx, cy, r, color);

  sprite.setTextDatum(MC_DATUM);
}

// Shared 3x4 numeric keypad — used by the unlock PIN screen and the
// Settings > Change PIN flow. `value` is the digits entered so far (0-4).
// Key positions come from config.h (PIN_COLS / PIN_ROWS / PIN_KEY_LAYOUT);
// touch.cpp's pinKeypadHit() reads the same constants, so drawing and
// hit-testing can't drift apart.
void drawPinKeypad(const char *title, const char *prompt, const String &value,
                   char pressedKey, int dotsShift, bool error)
{
  clearScreen();
  drawTopTitle(title);

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(error ? TFT_RED : COL_CHROME, COL_BG);
  sprite.drawString(prompt, 120, PIN_PROMPT_Y);

  // Entry dots: filled = typed, ring = still to go.
  uint16_t dotColor = error ? (uint16_t)TFT_RED : COL_PINK;
  for (int i = 0; i < 4; i++)
  {
    int cx = 120 + dotsShift + (i - 2) * PIN_DOT_SPACING + PIN_DOT_SPACING / 2;
    if (error || i < (int)value.length())
      sprite.fillCircle(cx, PIN_DOTS_Y, 5, dotColor);
    else
      sprite.drawCircle(cx, PIN_DOTS_Y, 5, COL_DIM);
  }

  // Round keys
  sprite.setTextSize(2);
  for (int r = 0; r < 4; r++)
  {
    for (int c = 0; c < 3; c++)
    {
      char k = PIN_KEY_LAYOUT[r][c];
      int cx = PIN_COLS[c];
      int cy = PIN_ROWS[r];
      bool isAction = (k == 'C' || k == '<');
      uint16_t ring = isAction ? COL_PINK : COL_CHROME;
      char label[2] = {k, '\0'};

      if (k == pressedKey)
      {
        sprite.fillCircle(cx, cy, PIN_KEY_R, ring);
        sprite.setTextColor(COL_BG, ring);
      }
      else
      {
        sprite.drawCircle(cx, cy, PIN_KEY_R, ring);
        sprite.setTextColor(isAction ? COL_PINK : COL_TEXT, COL_BG);
      }
      sprite.drawString(label, cx, cy + 1);
    }
  }
  sprite.setTextSize(1);

  sprite.pushSprite(0, 0);
}

void drawStartStopButton(bool running, int y)
{
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);
  sprite.setTextColor(running ? COL_PINK : COL_CHROME, COL_BG);
  sprite.drawString(running ? "STOP" : "START", 120, y);
}

// ============================================================
// BOOT ANIMATION
// ============================================================

void bootAnimation()
{
  for (int i = 0; i < 6; i++)
  {
    tft.fillScreen(TFT_BLACK);
    for (int j = 0; j < 30; j++)
    {
      int y = random(10, 230);
      tft.drawFastHLine(random(0, 100), y, random(10, 140), COL_CHROME);
    }
    delay(50);
  }
  tft.fillScreen(TFT_BLACK);

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_CHROME, TFT_BLACK);
  tft.setTextSize(3);
  tft.drawString("WOOHP", 120, 100);
  delay(600);

  tft.setTextColor(COL_PINK, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("AGENT EVI", 120, 145);
  delay(600);

  tft.fillScreen(TFT_BLACK);
}

// ============================================================
// SHAKE REACTION — single state now: WHOA only
// ============================================================

void drawShakeReaction(int meterPercent)
{
  // Easter egg: shake it again and again and it gets dizzy, then gives up.
  static unsigned long lastShake = 0;
  static int streak = 0;
  unsigned long now = millis();
  streak = (lastShake != 0 && now - lastShake < 8000) ? streak + 1 : 1;
  lastShake = now;

  const char *face = "(@_@;)";
  const char *line = "WHOA!";
  if (streak >= 5)
  {
    face = "(x_x)";
    line = "I SURRENDER, AGENT!";
  }
  else if (streak >= 3)
  {
    face = "(@o@)";
    line = "OKAY OKAY, STOP!";
  }

  clearScreen();
  sprite.setTextDatum(MC_DATUM);

  sprite.setTextColor(COL_PINK, COL_BG);
  sprite.setTextSize(2);
  sprite.drawString(face, 120, 85);

  sprite.setTextSize(1);
  sprite.drawString(line, 120, 112);

  int barW = 160, barH = 14;
  int filled = (barW * meterPercent) / 100;
  sprite.drawRect(40, 135, barW, barH, COL_CHROME);
  sprite.fillRect(40, 135, filled, barH, COL_PINK);
  sprite.setTextColor(COL_CHROME, COL_BG);
  sprite.drawString(String(meterPercent) + "%", 120, 165);

  sprite.pushSprite(0, 0);
}