#include "pet.h"
#include <Preferences.h>
#include <math.h>
#include <time.h>
#include "globals.h"
#include "config.h"
#include "display.h"
#include "wifitime.h"

// ============================================================
// BLIP — Home-screen pet
// ============================================================

enum PetState : uint8_t
{
  PET_IDLE,
  PET_WALK,
  PET_HAPPY,
  PET_SLEEP,
  PET_DIZZY
};

static PetState state = PET_IDLE;
static int px = 120;      // centre x
static int targetX = 120; // where it is walking to
static int dir = 1;       // +1 right, -1 left
static uint32_t frameNo = 0;
static unsigned long stateUntil = 0;
static int blink = 0; // frames of blink left

static uint8_t happiness = 80; // 0..100, drops 1 per 10 min, +10 per pet
static uint16_t petCount = 0;
static uint32_t experience = 0;
static bool dirty = false;
static unsigned long lastSave = 0;
static unsigned long lastDecay = 0;
static unsigned long lastUpdate = 0;
static unsigned long lastMoodRead = 0;
static int moodNow = -1; // -1 = unknown / too old

// ------------------------------------------------------------
// Persistence (NVS namespace "pet")
// ------------------------------------------------------------

static void petSave()
{
  Preferences p;
  if (!p.begin("pet", false))
    return;
  p.putUChar("hap", happiness);
  p.putUShort("cnt", petCount);
  p.putUInt("xp", experience);
  p.end();
  dirty = false;
  lastSave = millis();
}

void petInit()
{
  Preferences p;
  if (p.begin("pet", false))
  {
    happiness = p.getUChar("hap", 80);
    petCount = p.getUShort("cnt", 0);
    experience = p.getUInt("xp", 0);
    p.end();
  }
  px = targetX = 120;
  lastDecay = millis();
  stateUntil = 0;
}

// Read-only peek at the latest mood-log entry (does not touch mood.cpp).
// Returns the mood index, or -1 if there is none or it is older than 12 h.
static int readLatestMood()
{
  Preferences p;
  if (!p.begin("moodlog", true))
    return -1;

  int result = -1;
  unsigned long count = p.getULong("count", 0);
  if (count > 0)
  {
    int slot = (count - 1) % MAX_MOOD_ENTRIES;
    int idx = p.getInt(("mi" + String(slot)).c_str(), -1);
    long ts = p.getLong(("mt" + String(slot)).c_str(), 0);
    time_t now = time(nullptr);
    if (idx >= 0 && idx < MOOD_COUNT && now > 1700000000 && ts > 1700000000 &&
        (long)now - ts < 12L * 3600L)
      result = idx;
  }
  p.end();
  return result;
}

// ------------------------------------------------------------
// Behaviour
// ------------------------------------------------------------

void petUpdate()
{
  unsigned long now = millis();
  bool justArrived = (now - lastUpdate > 1000); // we weren't on Home for a while
  lastUpdate = now;
  frameNo++;

  if (justArrived || now - lastMoodRead > 60000UL)
  {
    moodNow = readLatestMood();
    lastMoodRead = now;
  }

  if (now - lastDecay > 600000UL)
  {
    lastDecay = now;
    if (happiness > 0)
    {
      happiness--;
      dirty = true;
    }
  }

  // Nap when nobody has touched the watch for a while
  bool night = wifiTimeSynced && (hh >= 23 || hh < 7);
  unsigned long napAfter = night ? PET_NIGHT_SLEEP_AFTER_MS : PET_SLEEP_AFTER_MS;
  bool wantSleep = (now - lastActivityMillis) > napAfter;

  if (state == PET_SLEEP)
  {
    if (!wantSleep)
    {
      state = PET_IDLE;
      stateUntil = now + 1200;
    }
  }
  else if (wantSleep && state != PET_DIZZY)
  {
    state = PET_SLEEP;
    if (dirty)
      petSave();
  }

  if (blink > 0)
    blink--;
  else if (random(100) < 3)
    blink = 2;

  switch (state)
  {
  case PET_IDLE:
    if (now >= stateUntil)
    {
      if (random(100) < 55)
      {
        targetX = random(PET_X_MIN, PET_X_MAX + 1);
        if (abs(targetX - px) < 16)
          targetX = constrain(px + (random(2) ? 40 : -40), PET_X_MIN, PET_X_MAX);
        dir = (targetX > px) ? 1 : -1;
        state = PET_WALK;
      }
      else
      {
        stateUntil = now + random(1500, 4000);
      }
    }
    break;

  case PET_WALK:
    px += dir * 3;
    if ((dir > 0 && px >= targetX) || (dir < 0 && px <= targetX))
    {
      px = targetX;
      state = PET_IDLE;
      stateUntil = now + random(1500, 4000);
    }
    break;

  case PET_HAPPY:
  case PET_DIZZY:
    if (now >= stateUntil)
    {
      state = PET_IDLE;
      stateUntil = now + 800;
    }
    break;

  case PET_SLEEP:
    break;
  }

  if (dirty && now - lastSave > 60000UL)
    petSave();
}

bool petHit(int x, int y)
{
  return abs(x - px) <= 24 && y >= 130 && y <= 172;
}

void petPet()
{
  state = PET_HAPPY;
  stateUntil = millis() + 1600;
  blink = 0;
  happiness = (happiness > 90) ? 100 : happiness + 10;
  if (petCount < 65535)
    petCount++;
  dirty = true;
}

void petCelebrateMission()
{
  state = PET_HAPPY;
  stateUntil = millis() + 4000;
  blink = 0;
  happiness = (happiness > 95) ? 100 : happiness + 5;
  experience++;
  dirty = true;
  petSave();
}

uint32_t petExperience()
{
  return experience;
}

void petOnShake()
{
  state = PET_DIZZY;
  stateUntil = millis() + 1800 + 2500; // the shake overlay takes the first 1.8 s
}

unsigned int petFrameDelayMs()
{
  return (state == PET_SLEEP) ? PET_SLEEP_FRAME_MS : PET_FRAME_MS;
}

// ------------------------------------------------------------
// Drawing
// ------------------------------------------------------------

static void drawEyeLine(int cx, int ey, uint16_t ink)
{
  sprite.drawFastHLine(cx - 2, ey + 1, 5, ink);
}

void drawPet()
{
  const uint16_t ink = TFT_BLACK;
  const uint16_t body = COL_PINK;
  const int gy = PET_GROUND_Y;

  bool asleep = (state == PET_SLEEP);
  bool walking = (state == PET_WALK);
  bool happy = (state == PET_HAPPY);
  bool dizzy = (state == PET_DIZZY);
  bool sad = (happiness < 30) && !asleep && !happy && !dizzy;

  int lift = (happy && (frameNo % 4) < 2) ? 4 : 0; // hop
  int bob = 0;
  if (asleep)
    bob = frameNo % 2;
  else if (walking)
    bob = frameNo % 2;
  else
    bob = ((frameNo / 5) % 2) ? 0 : 1;

  int top = gy - 24 - lift + bob;
  int feetY = gy - 4 - lift;
  int lx = walking ? dir * 2 : 0; // look in the walking direction
  int ey = top + 8;
  int my = top + 14;

  sprite.setTextDatum(MC_DATUM);
  sprite.setTextSize(1);

  // shadow
  int shadowW = lift ? 12 : 18;
  sprite.drawFastHLine(px - shadowW / 2, gy + 2, shadowW, COL_DIM);

  // antenna (the "blip")
  int sway = walking ? -dir * 2 : 0;
  if (moodNow == 5 && !asleep) // CHAOS: wobbly
    sway += ((frameNo % 4) < 2) ? -2 : 2;
  sprite.drawLine(px, top, px + sway, top - 6, COL_CHROME);
  sprite.fillCircle(px + sway, top - 7, 2, (happy || ((frameNo / 5) % 2)) ? COL_TEXT : COL_CHROME);

  // body
  sprite.fillRoundRect(px - 13, top, 26, 20, 9, body);

  // feet
  int lUp = (walking && (frameNo % 4) < 2) ? 2 : 0;
  int rUp = (walking && (frameNo % 4) >= 2) ? 2 : 0;
  sprite.fillRoundRect(px - 9, feetY - lUp, 7, 4, 2, COL_CHROME);
  sprite.fillRoundRect(px + 2, feetY - rUp, 7, 4, 2, COL_CHROME);

  // ---- eyes ----
  bool shades = (petCount >= PET_SUNGLASSES_AT) && !asleep && !dizzy;
  if (shades)
  {
    sprite.fillRoundRect(px - 11 + lx, ey - 3, 9, 6, 2, ink);
    sprite.fillRoundRect(px + 2 + lx, ey - 3, 9, 6, 2, ink);
    sprite.drawFastHLine(px - 2 + lx, ey - 2, 4, ink);
    sprite.drawPixel(px - 9 + lx, ey - 2, COL_TEXT);
    sprite.drawPixel(px + 4 + lx, ey - 2, COL_TEXT);
  }
  else if (asleep)
  {
    drawEyeLine(px - 6, ey, ink);
    drawEyeLine(px + 6, ey, ink);
  }
  else if (dizzy)
  {
    for (int s = -1; s <= 1; s += 2)
    {
      int cx = px + s * 6;
      sprite.drawLine(cx - 2, ey - 2, cx + 2, ey + 2, ink);
      sprite.drawLine(cx - 2, ey + 2, cx + 2, ey - 2, ink);
    }
  }
  else if (happy)
  {
    for (int s = -1; s <= 1; s += 2)
    {
      int cx = px + s * 6;
      sprite.drawLine(cx - 3, ey + 2, cx, ey - 1, ink);
      sprite.drawLine(cx, ey - 1, cx + 3, ey + 2, ink);
    }
  }
  else if (blink > 0 || (moodNow == 1 && !sad)) // blink, or CALM = eyes softly closed
  {
    drawEyeLine(px - 6 + lx, ey, ink);
    drawEyeLine(px + 6 + lx, ey, ink);
  }
  else if (moodNow == 5) // CHAOS: mismatched eyes
  {
    sprite.fillCircle(px - 6, ey, 3, ink);
    sprite.fillCircle(px + 6, ey, 1, ink);
  }
  else if (moodNow == 3) // STRESSED: wide eyes + worried brows
  {
    sprite.fillCircle(px - 6, ey, 3, ink);
    sprite.fillCircle(px + 6, ey, 3, ink);
    sprite.drawLine(px - 10, ey - 6, px - 4, ey - 4, ink);
    sprite.drawLine(px + 10, ey - 6, px + 4, ey - 4, ink);
  }
  else
  {
    sprite.fillCircle(px - 6 + lx, ey, 2, ink);
    sprite.fillCircle(px + 6 + lx, ey, 2, ink);
    if (moodNow == 2) // TIRED: heavy lids
    {
      sprite.fillRect(px - 9 + lx, ey - 3, 7, 3, body);
      sprite.fillRect(px + 3 + lx, ey - 3, 7, 3, body);
      sprite.drawFastHLine(px - 9 + lx, ey - 1, 7, ink);
      sprite.drawFastHLine(px + 3 + lx, ey - 1, 7, ink);
    }
  }

  // ---- mouth ----
  if (asleep)
  {
    sprite.drawCircle(px, my + 1, (frameNo % 2) ? 2 : 1, ink);
  }
  else if (dizzy)
  {
    for (int i = -4; i < 4; i += 2)
      sprite.drawLine(px + i, my + ((i / 2) % 2 ? 0 : 2), px + i + 2, my + ((i / 2) % 2 ? 2 : 0), ink);
  }
  else if (happy)
  {
    sprite.fillTriangle(px - 4, my - 1, px + 4, my - 1, px, my + 4, ink);
    sprite.fillCircle(px - 10, my - 1, 1, COL_TEXT); // blush
    sprite.fillCircle(px + 10, my - 1, 1, COL_TEXT);
  }
  else if (sad)
  {
    sprite.drawLine(px - 4, my + 3, px - 2, my + 1, ink);
    sprite.drawFastHLine(px - 2, my + 1, 5, ink);
    sprite.drawLine(px + 2, my + 1, px + 4, my + 3, ink);
  }
  else if (moodNow == 4 || moodNow == 2) // MEH / TIRED: flat
  {
    sprite.drawFastHLine(px - 3, my + 2, 7, ink);
  }
  else if (moodNow == 3 || moodNow == 5) // STRESSED / CHAOS: wavy
  {
    sprite.drawLine(px - 5, my + 2, px - 3, my, ink);
    sprite.drawLine(px - 3, my, px - 1, my + 2, ink);
    sprite.drawLine(px - 1, my + 2, px + 1, my, ink);
    sprite.drawLine(px + 1, my, px + 3, my + 2, ink);
    sprite.drawLine(px + 3, my + 2, px + 5, my, ink);
  }
  else // default / HAPPY / CALM: small smile
  {
    sprite.drawLine(px - 4, my, px - 2, my + 2, ink);
    sprite.drawFastHLine(px - 2, my + 2, 5, ink);
    sprite.drawLine(px + 2, my + 2, px + 4, my, ink);
  }

  // ---- extras ----
  if (asleep)
  {
    int zy = top - 3 - (int)(frameNo % 4) * 2;
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("z", px + 16, zy);
  }
  else if (happy)
  {
    int a = frameNo % 8;
    drawHeart(px - 19, top + 8 - a * 2, 8, COL_PINK);
    drawHeart(px + 19, top + 12 - ((a + 4) % 8) * 2, 8, COL_PINK);
  }
  else if (dizzy)
  {
    for (int k = 0; k < 3; k++)
    {
      float ang = frameNo * 0.7f + k * 2.094f;
      sprite.fillCircle(px + (int)(cosf(ang) * 15), top - 4 + (int)(sinf(ang) * 4), 1, COL_TEXT);
    }
  }
  else if (sad && ((frameNo / 5) % 2))
  {
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("!", px + 18, top + 2);
  }
  else if (moodNow == 3) // STRESSED: sweat drop
  {
    sprite.fillTriangle(px + 15, ey - 5, px + 13, ey - 1, px + 17, ey - 1, COL_CHROME);
    sprite.fillCircle(px + 15, ey, 2, COL_CHROME);
  }
}
