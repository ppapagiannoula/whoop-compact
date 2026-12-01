#include "display.h"
#include "globals.h"
#include "config.h"
#include "settings.h"
#include "battery.h"

// ============================================================
// SETTINGS MENU
// ============================================================

void drawSettingsMenu()
{
    clearScreen();
    drawTopTitle("SETTINGS");

    drawSelectableList(settingsItems, SETTINGS_COUNT, selectedSetting, LIST_START_Y, LIST_SPACING);

    sprite.pushSprite(0, 0);
}

// ============================================================
// DISPLAY — theme and screen timeout on ONE screen.
// Row = small label, "<  value  >". Taps are handled in touch.cpp
// (handleDisplaySettingsTap) using the DISPLAY_* constants in config.h.
// ============================================================

// Short names so they fit between the arrows on the round screen.
static const char *themeShortName(int t)
{
    switch (t)
    {
    case THEME_MATRIX:
        return "MATRIX";
    case THEME_CYBERPUNK:
        return "CYBERPUNK";
    default:
        return "CLASSIC";
    }
}

static void drawDisplayRow(int row, const char *label, const String &value)
{
    int y = DISPLAY_ROW_Y[row];
    sprite.setTextDatum(MC_DATUM);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(label, 120, y - 14);

    drawChevron(DISPLAY_CHEVRON_LEFT_X, y + 4, 0, COL_PINK);
    drawChevron(DISPLAY_CHEVRON_RIGHT_X, y + 4, 1, COL_PINK);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(value, 120, y + 4);
}

void drawDisplayScreen()
{
    clearScreen();
    drawTopTitle("DISPLAY");

    drawDisplayRow(DISPLAY_ROW_THEME, "THEME", String(themeShortName(selectedTheme)));
    drawDisplayRow(DISPLAY_ROW_TIMEOUT, "SCREEN TIMEOUT", String(screenTimeoutMinutes) + " MIN");

    sprite.pushSprite(0, 0);
}

void drawSystemMenu()
{
    clearScreen();
    drawTopTitle("SYSTEM");
    drawSelectableList(systemItems, SYSTEM_COUNT, selectedSystem, LIST_START_Y, LIST_SPACING);
    sprite.pushSprite(0, 0);
}

void drawSystemInfoScreen()
{
    clearScreen();
    drawTopTitle("SYSTEM INFO");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_TEXT, COL_BG);
    sprite.drawString("WOOHP COMPACT", 120, 90);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("FIRMWARE: 1.0.0", 120, 115);
    sprite.drawString("DISPLAY: GC9A01", 120, 135);
    sprite.drawString("UPTIME: " + String(millis() / 60000UL) + " MIN", 120, 155);
    sprite.drawString("FREE RAM: " + String(ESP.getFreeHeap() / 1024) + " KB", 120, 175);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("TAP 3X: MATRIX RAIN", 120, 195);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("SWIPE RIGHT: BACK", 120, 211);

    sprite.pushSprite(0, 0);
}

void drawFactoryResetScreen()
{
    clearScreen();
    drawTopTitle("FACTORY RESET");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("RESET ALL SETTINGS?", 120, 95);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("TAP RESET TO CONFIRM", 120, 125);
    sprite.drawString("TAP CANCEL TO KEEP", 120, 145);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("RESET", 78, 180);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("CANCEL", 165, 180);
    sprite.pushSprite(0, 0);
}

void drawMatrixRainAnimation()
{
    const int center = 120;
    const int radius = 116;
    const int streamCount = 18;
    const int tailLength = 6;
    const int frameCount = 75;
    const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ@#$%";
    const int charsetLength = sizeof(charset) - 1;
    int streamX[streamCount];
    int streamY[streamCount];
    int streamTop[streamCount];
    int streamBottom[streamCount];

    for (int stream = 0; stream < streamCount; stream++)
    {
        streamX[stream] = 12 + stream * 13;
        int offset = streamX[stream] - center;
        int halfHeight = (offset * offset < radius * radius)
                             ? (int)sqrt((float)(radius * radius - offset * offset))
                             : 0;
        streamTop[stream] = center - halfHeight;
        streamBottom[stream] = center + halfHeight;
        streamY[stream] = streamTop[stream] - random(0, 90);
    }

    for (int frame = 0; frame < frameCount; frame++)
    {
        clearScreen();
        sprite.setTextDatum(MC_DATUM);
        sprite.setTextSize(1);

        for (int stream = 0; stream < streamCount; stream++)
        {
            for (int tail = tailLength - 1; tail >= 0; tail--)
            {
                int y = streamY[stream] - tail * 10;
                int dy = y - center;
                int dx = streamX[stream] - center;
                if (dx * dx + dy * dy > radius * radius)
                    continue;

                char symbol[2] = {charset[random(charsetLength)], '\0'};
                uint16_t color = tail == 0 ? TFT_WHITE : (tail < 3 ? 0x07E0 : 0x01E0);
                sprite.setTextColor(color, COL_BG);
                sprite.drawString(symbol, streamX[stream], y);
            }

            streamY[stream] += 10;
            if (streamY[stream] - tailLength * 10 > streamBottom[stream])
                streamY[stream] = streamTop[stream] - random(20, 100);
        }

        // Concentric dark rings soften the final 10 pixels of the circular bezel.
        sprite.drawCircle(center, center, radius, 0x01E0);
        sprite.drawCircle(center, center, radius - 3, 0x0120);
        sprite.drawCircle(center, center, radius - 6, 0x0080);
        sprite.drawCircle(center, center, radius - 9, COL_BG);
        sprite.pushSprite(0, 0);
        delay(40);
    }

    drawSystemInfoScreen();
}

void drawAboutScanAnimation()
{
    const int centerX = 120;
    const int centerY = 120;
    const int frameCount = 20; // 2 seconds at 100 ms per frame

    for (int frame = 0; frame < frameCount; frame++)
    {
        clearScreen();
        sprite.setTextDatum(MC_DATUM);
        sprite.setTextSize(1);
        sprite.setTextColor(COL_CHROME, COL_BG);
        sprite.drawString("WOOHP IDENTITY SCAN", centerX, 35);

        int radius = 18 + frame * 4;
        sprite.drawCircle(centerX, centerY, radius, COL_PINK);
        sprite.drawCircle(centerX, centerY, radius / 2, COL_PURPLE);
        sprite.drawLine(centerX - 72, centerY, centerX + 72, centerY, COL_DIM);
        sprite.drawLine(centerX, centerY - 72, centerX, centerY + 72, COL_DIM);
        sprite.drawCircle(centerX, centerY, 8, COL_PINK);
        sprite.drawLine(centerX - 45, centerY - 45, centerX - 22, centerY - 45, COL_PINK);
        sprite.drawLine(centerX - 45, centerY - 45, centerX - 45, centerY - 22, COL_PINK);
        sprite.drawLine(centerX + 45, centerY + 45, centerX + 22, centerY + 45, COL_PINK);
        sprite.drawLine(centerX + 45, centerY + 45, centerX + 45, centerY + 22, COL_PINK);

        char decrypt[21];
        for (int i = 0; i < 20; i++)
            decrypt[i] = (char)random(33, 126);
        decrypt[20] = '\0';
        sprite.setTextColor(COL_TEXT, COL_BG);
        sprite.drawString(decrypt, centerX, 175);

        if (frame >= 15)
        {
            sprite.setTextColor(COL_PINK, COL_BG);
            sprite.drawString("IDENTITY: VERIFIED", centerX, 190);
        }

        sprite.pushSprite(0, 0);
        delay(100);
    }

    clearScreen();
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("IDENTITY: VERIFIED", centerX, 105);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("CLEARANCE: LEVEL 5", centerX, 130);
    sprite.pushSprite(0, 0);
    delay(300);
}

void drawAboutScreen()
{
    clearScreen();
    drawTopTitle("ABOUT WOOHP");

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_TEXT, COL_BG);
    sprite.drawString("WOOHP COMPACT", 120, 85);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("BUILD 1.0.0", 120, 108);
    sprite.drawString("STATUS: ONLINE", 120, 128);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("CREATED FOR", 120, 158);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("THE CURIOUS", 120, 177);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("2026", 120, 205);

    sprite.pushSprite(0, 0);
}

void drawSleepScreen(int tick)
{
    clearScreen();
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("( - _ - )", 120, 108);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("zZZ", 145 + (tick % 3) * 3, 88 - (tick % 3) * 4);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString("DOUBLE-TAP TO WAKE", 120, 175);
    sprite.pushSprite(0, 0);
}

void drawWakeAnimation()
{
    setBacklightBrightness(20);

    // Wake flash: 150 ms, with the backlight ramping up from the sleep level.
    for (int frame = 0; frame < 3; frame++)
    {
        clearScreen();
        sprite.setTextDatum(MC_DATUM);
        sprite.setTextSize(2);
        sprite.setTextColor(COL_PINK, COL_BG);
        sprite.drawString("( o.o ! )", 120, 115);
        sprite.pushSprite(0, 0);
        setBacklightBrightness(20 + frame * 40);
        delay(50);
    }

    // Smile reveal: 400 ms, with a circle expanding toward the bezel.
    for (int frame = 0; frame < 8; frame++)
    {
        clearScreen();
        sprite.setTextDatum(MC_DATUM);
        sprite.setTextSize(2);
        sprite.setTextColor(COL_PINK, COL_BG);
        sprite.drawString("( ^ w ^ )", 120, 115);
        sprite.drawCircle(120, 120, 18 + frame * 14, COL_CHROME);
        sprite.pushSprite(0, 0);
        setBacklightBrightness(100);
        delay(50);
    }
}

// ============================================================
// BATTERY — diagnostics, also the place to check wiring
// ============================================================

void drawBatteryScreen()
{
    batteryUpdate(true);

    clearScreen();
    drawTopTitle("BATTERY");
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);

    if (!isBatteryAvailable())
    {
        sprite.setTextColor(COL_CHROME, COL_BG);
        sprite.drawString("USB POWER ONLY", 120, 100);
        sprite.setTextColor(COL_DIM, COL_BG);
        sprite.drawString("SET HAS_BATTERY 1", 120, 128);
        sprite.drawString("IN config.h", 120, 144);
        sprite.drawString("AFTER CONNECTING", 120, 166);
        sprite.drawString("A LIPO", 120, 182);
        sprite.pushSprite(0, 0);
        return;
    }

    int pct = getBatteryPercent();
    sprite.setTextSize(3);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(pct >= 0 ? String(pct) + "%" : String("--"), 120, 100);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString(isBatteryCharging() ? "CHARGING" : "ON BATTERY", 120, 135);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(String(getBatteryMillivolts()) + " mV", 120, 155);
    sprite.drawString("PIN: " + String(getBatteryRawPinMillivolts()) + " mV", 120, 172);
    sprite.drawString("TAP TO REFRESH", 120, 205);

    sprite.pushSprite(0, 0);
}
