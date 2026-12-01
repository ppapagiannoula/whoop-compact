#include "display.h"
#include "globals.h"
#include "config.h"

// ============================================================
// PIN ENTRY SCREEN (device unlock)
// ============================================================

void drawPinScreen()
{
    drawPinKeypad("AGENT ACCESS", "ENTER CODE", enteredPin);
}

void drawPinDenial()
{
    clearScreen();
    drawTopTitle("AGENT ACCESS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("ACCESS DENIED", 120, 95);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("NICE TRY, AGENT.", 120, 135);

    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("ATTEMPT FAILED", 120, 165);

    sprite.pushSprite(0, 0);
}

void drawPinLockout(int secondsLeft)
{
    clearScreen();
    drawTopTitle("AGENT ACCESS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("LOCKED", 120, 95);

    sprite.setTextSize(3);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(String(secondsLeft), 120, 138);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("TOO MANY ATTEMPTS", 120, 178);

    sprite.pushSprite(0, 0);
}

// Hidden PIN codes (see touch.cpp) land here.
void drawPinEasterEgg(const char *line1, const char *line2)
{
    clearScreen();
    drawTopTitle("AGENT ACCESS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(line1, 120, 105);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString(line2, 120, 140);

    sprite.pushSprite(0, 0);
}

void drawPinSuccess()
{
    clearScreen();
    drawTopTitle("AGENT ACCESS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("CLEARANCE", 120, 100);
    sprite.drawString("GRANTED", 120, 130);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("WELCOME BACK", 120, 180);

    sprite.pushSprite(0, 0);
}

// ============================================================
// CHANGE PIN FLOW (Settings > Change PIN) — reuses drawPinKeypad
// ============================================================

void drawChangePinNewScreen()
{
    drawPinKeypad("SETTINGS", "NEW PIN", pinNewBuffer);
}

void drawChangePinConfirmScreen()
{
    drawPinKeypad("SETTINGS", "CONFIRM NEW PIN", pinEntryBuffer);
}

void drawPinChangedScreen()
{
    clearScreen();
    drawTopTitle("SETTINGS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("PIN UPDATED", 120, 110);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("NEW CODE SAVED", 120, 145);

    sprite.pushSprite(0, 0);
}

void drawPinMismatchScreen()
{
    clearScreen();
    drawTopTitle("SETTINGS");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("NO MATCH", 120, 110);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("TRY AGAIN", 120, 145);

    sprite.pushSprite(0, 0);
}
