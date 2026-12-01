#include "weather.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>
#include "globals.h"
#include "config.h"
#include "display.h"
#include "net.h"
#include "wifi_util.h"
#include "wifitime.h"

static Preferences weatherPrefs;

static String extractObjectString(const String &json, const char *key)
{
    String needle = "\"";
    needle += key;
    needle += "\":{";

    int start = json.indexOf(needle);
    if (start < 0)
        return "";

    start = json.indexOf('{', start);
    if (start < 0)
        return "";

    int depth = 0;
    int end = -1;
    for (int i = start; i < json.length(); i++)
    {
        if (json[i] == '{')
            depth++;
        else if (json[i] == '}')
        {
            depth--;
            if (depth == 0)
            {
                end = i;
                break;
            }
        }
    }

    if (end < 0)
        return "";

    return json.substring(start + 1, end);
}

static float readFloatFromObject(const String &obj, const char *key)
{
    String needle = "\"";
    needle += key;
    needle += "\":";

    int idx = obj.indexOf(needle);
    if (idx < 0)
        return 0.0f;

    idx += needle.length();
    while (idx < obj.length() && (obj[idx] == ' ' || obj[idx] == '\n' || obj[idx] == '\r' || obj[idx] == '\t'))
        idx++;

    int end = idx;
    while (end < obj.length() && obj[end] != ',' && obj[end] != '}')
        end++;

    String value = obj.substring(idx, end);
    return value.toFloat();
}

static int readIntFromObject(const String &obj, const char *key)
{
    return (int)readFloatFromObject(obj, key);
}

static float readFirstArrayValue(const String &obj, const char *key)
{
    String needle = "\"";
    needle += key;
    needle += "\":[";

    int idx = obj.indexOf(needle);
    if (idx < 0)
        return 0.0f;

    idx = obj.indexOf('[', idx);
    if (idx < 0)
        return 0.0f;

    idx++;
    while (idx < obj.length() && (obj[idx] == ' ' || obj[idx] == '\n' || obj[idx] == '\r' || obj[idx] == '\t'))
        idx++;

    int end = idx;
    while (end < obj.length() && obj[end] != ',' && obj[end] != ']')
        end++;

    String value = obj.substring(idx, end);
    return value.toFloat();
}

static bool hasField(const String &obj, const char *key)
{
    String needle = "\"";
    needle += key;
    needle += "\":";
    return obj.indexOf(needle) >= 0;
}

static const char *weatherCodeToText(int code)
{
    switch (code)
    {
    case 0:
        return "CLEAR";
    case 1:
    case 2:
        return "PARTLY CLOUDY";
    case 3:
        return "OVERCAST";
    case 45:
    case 48:
        return "FOGGY";
    case 51:
    case 53:
    case 55:
    case 56:
    case 57:
        return "DRIZZLE";
    case 61:
    case 63:
    case 65:
    case 66:
    case 67:
    case 80:
    case 81:
    case 82:
        return "RAIN";
    case 71:
    case 73:
    case 75:
    case 77:
    case 85:
    case 86:
        return "SNOW";
    case 95:
    case 96:
    case 99:
        return "THUNDERSTORM";
    default:
        return "CLEAR";
    }
}

// ------------------------------------------------------------
// Icons — drawn from shapes (the built-in font has no sun/moon/cloud glyphs,
// so the old "☀" string rendered as garbage blocks).
// ------------------------------------------------------------

static int weatherAnimFrame = 0;

static void drawSun(int x, int y, int r, uint16_t color, int f)
{
    sprite.fillCircle(x, y, r, color);
    float spin = f * 0.07f; // rays slowly rotate
    for (int i = 0; i < 8; i++)
    {
        float a = i * PI / 4.0f + spin;
        int x1 = x + (int)(cosf(a) * (r + 4));
        int y1 = y + (int)(sinf(a) * (r + 4));
        int x2 = x + (int)(cosf(a) * (r + 10));
        int y2 = y + (int)(sinf(a) * (r + 10));
        sprite.drawLine(x1, y1, x2, y2, color);
    }
}

static void drawMoon(int x, int y, int r, uint16_t color)
{
    sprite.fillCircle(x, y, r, color);
    sprite.fillCircle(x + r / 2, y - r / 4, r - 2, COL_BG); // carve the crescent
}

static void drawCloud(int x, int y, uint16_t color)
{
    sprite.fillCircle(x - 10, y + 4, 8, color);
    sprite.fillCircle(x + 1, y - 3, 11, color);
    sprite.fillCircle(x + 12, y + 4, 8, color);
    sprite.fillRect(x - 10, y + 4, 23, 8, color);
}

static void drawWeatherIcon(int code, bool day, int x, int y, int f)
{
    uint16_t sunColor = COL_PINK;
    uint16_t cloudColor = COL_CHROME;
    int drift = (int)(sinf(f * 0.12f) * 3.0f); // clouds sway gently

    if (code == 0)
    {
        if (day)
            drawSun(x, y, 9, sunColor, f);
        else
        {
            drawMoon(x, y, 13, COL_TEXT);
            // twinkling stars
            if ((f / 5) % 2 == 0)
                sprite.fillCircle(x + 15, y - 14, 1, COL_CHROME);
            if ((f / 7) % 2 == 0)
                sprite.fillCircle(x + 9, y + 15, 1, COL_CHROME);
            if ((f / 6) % 3 != 0)
                sprite.fillCircle(x - 16, y - 10, 1, COL_CHROME);
        }
    }
    else if (code == 1 || code == 2)
    {
        if (day)
            drawSun(x - 8, y - 7, 6, sunColor, f);
        else
            drawMoon(x - 8, y - 7, 9, COL_TEXT);
        drawCloud(x + 4 + drift, y + 5, cloudColor);
    }
    else if (code == 3)
    {
        drawCloud(x + drift, y, cloudColor);
    }
    else if (code == 45 || code == 48)
    {
        for (int i = 0; i < 4; i++)
        {
            int sway = (int)(sinf(f * 0.15f + i) * 4.0f);
            sprite.drawFastHLine(x - 18 + i * 3 + sway, y - 10 + i * 8, 36 - i * 6, cloudColor);
        }
    }
    else if (code >= 51 && code <= 57)
    {
        drawCloud(x, y - 4, cloudColor);
        for (int i = 0; i < 3; i++)
        {
            int dy = (f * 2 + i * 4) % 10;
            sprite.drawLine(x - 8 + i * 9, y + 11 + dy, x - 10 + i * 9, y + 14 + dy, cloudColor);
        }
    }
    else if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82))
    {
        drawCloud(x, y - 4, cloudColor);
        for (int i = 0; i < 3; i++)
        {
            int dy = (f * 3 + i * 5) % 12; // drops fall
            sprite.drawLine(x - 8 + i * 9, y + 11 + dy, x - 10 + i * 9, y + 16 + dy, sunColor);
        }
    }
    else if ((code >= 71 && code <= 77) || code == 85 || code == 86)
    {
        drawCloud(x, y - 4, cloudColor);
        for (int i = 0; i < 3; i++)
        {
            int dy = (f + i * 4) % 13; // flakes drift down and sideways
            int dx = (int)(sinf(f * 0.2f + i * 2) * 2.0f);
            sprite.fillCircle(x - 8 + i * 9 + dx, y + 11 + dy, 2, COL_TEXT);
        }
    }
    else if (code >= 95)
    {
        drawCloud(x, y - 5, cloudColor);
        if ((f % 14) < 5) // lightning flashes
        {
            sprite.fillTriangle(x + 4, y + 8, x - 3, y + 19, x + 3, y + 19, sunColor);
            sprite.fillTriangle(x + 3, y + 15, x + 9, y + 15, x - 1, y + 27, sunColor);
        }
    }
    else
    {
        drawCloud(x + drift, y, cloudColor);
    }
}

// "14:05" for today, "01/10 14:05" for an older reading. Empty if unknown.
static String updatedStamp()
{
    if (weatherUpdatedEpoch <= 0)
        return "";

    time_t t = (time_t)weatherUpdatedEpoch;
    struct tm tmv;
    localtime_r(&t, &tmv);

    char buf[16];
    if (tmv.tm_mday == day && (tmv.tm_mon + 1) == month)
        snprintf(buf, sizeof(buf), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    else
        snprintf(buf, sizeof(buf), "%02d/%02d %02d:%02d", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_hour, tmv.tm_min);
    return String(buf);
}

// ------------------------------------------------------------
// Cache (NVS) — last good reading survives a reboot, so the Weather screen
// shows something useful even when the hotspot is off.
// ------------------------------------------------------------

static void weatherSaveCache()
{
    if (!weatherPrefs.begin("weather", false))
        return;
    weatherPrefs.putInt("ok", 1);
    weatherPrefs.putFloat("t", weatherTemp);
    weatherPrefs.putFloat("f", weatherFeelsLike);
    weatherPrefs.putFloat("lo", weatherLow);
    weatherPrefs.putFloat("hi", weatherHigh);
    weatherPrefs.putInt("c", weatherCode);
    weatherPrefs.putBool("d", weatherIsDay);
    weatherPrefs.putLong("e", weatherUpdatedEpoch);
    weatherPrefs.end();
}

void weatherLoadCache()
{
    if (!weatherPrefs.begin("weather", true))
        return;
    if (weatherPrefs.getInt("ok", 0) == 1)
    {
        weatherTemp = weatherPrefs.getFloat("t", 0);
        weatherFeelsLike = weatherPrefs.getFloat("f", 0);
        weatherLow = weatherPrefs.getFloat("lo", 0);
        weatherHigh = weatherPrefs.getFloat("hi", 0);
        weatherCode = weatherPrefs.getInt("c", 0);
        weatherIsDay = weatherPrefs.getBool("d", true);
        weatherUpdatedEpoch = weatherPrefs.getLong("e", 0);
        weatherCondition = weatherCodeToText(weatherCode);
        weatherReady = true;
        weatherLoadedFromCache = true;
    }
    weatherPrefs.end();
}

bool weatherNeedsRefresh()
{
    static const unsigned long REFRESH_MS = 10UL * 60UL * 1000UL;
    return !weatherReady || weatherFetchFailed || weatherLoadedFromCache ||
           (millis() - weatherLastUpdated > REFRESH_MS);
}

// ------------------------------------------------------------
// Screen
// ------------------------------------------------------------

static void drawWeatherMessage(const char *big, const char *line1, const char *line2)
{
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.setTextSize(2);
    sprite.drawString(big, 120, 105);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString(line1, 120, 138);
    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.drawString(line2, 120, 156);
}

void drawWeatherScreen(bool animFrameOnly)
{
    static uint32_t bandToken = 0;
    bool wiped = clearScreen();
    drawTopTitle("WEATHER");

    if (!weatherReady)
    {
        if (weatherLoading)
            drawWeatherMessage("UPDATING", "CONNECTING...", "");
        else if (!wifiConfigured())
            drawWeatherMessage("NO WI-FI SET", "EDIT include/secrets.h", "AND RE-FLASH");
        else
            drawWeatherMessage("OFFLINE", "TURN ON PHONE HOTSPOT", "TAP TO RETRY");
        sprite.pushSprite(0, 0);
        return;
    }

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.setTextSize(1);
    sprite.drawString("ATHENS, GR", 120, 74);

    drawWeatherIcon(weatherCode, weatherIsDay, 82, 104, weatherAnimFrame);
    drawDegreeValue((int)round(weatherTemp), 155, 104, 3, COL_TEXT);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString(weatherCondition, 120, 138);

    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.setTextDatum(MR_DATUM);
    sprite.drawString("FEELS LIKE", 108, 158);
    drawDegreeValue((int)round(weatherFeelsLike), 138, 158, 1, COL_DIM);

    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.setTextDatum(MR_DATUM);
    sprite.drawString("L", 78, 180);
    drawDegreeValue((int)round(weatherLow), 98, 180, 1, COL_PINK);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.setTextDatum(MR_DATUM);
    sprite.drawString("H", 148, 180);
    drawDegreeValue((int)round(weatherHigh), 168, 180, 1, COL_PINK);

    // Footer: tells you how fresh the numbers are.
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    String stamp = updatedStamp();
    if (weatherLoading)
    {
        sprite.setTextColor(COL_CHROME, COL_BG);
        sprite.drawString("UPDATING...", 120, 204);
    }
    else if (weatherFetchFailed)
    {
        sprite.setTextColor(TFT_RED, COL_BG);
        sprite.drawString(stamp.length() ? ("OFFLINE  " + stamp) : String("OFFLINE"), 120, 204);
    }
    else
    {
        sprite.setTextColor(COL_DIM, COL_BG);
        sprite.drawString(stamp.length() ? ("UPDATED " + stamp) : String("TAP TO REFRESH"), 120, 204);
    }

    // Only the animated icon changes between animation ticks; title, temperature text and
    // footer are identical, so only the icon rows go over SPI.
    if (animFrameOnly && bandPushAllowed(bandToken, wiped))
        pushSpriteRows(WEATHER_ANIM_BAND_Y0, WEATHER_ANIM_BAND_Y1);
    else
    {
        bandPushAllowed(bandToken, wiped); // just records this frame as the new baseline
        sprite.pushSprite(0, 0);
    }
}

// ------------------------------------------------------------
// Fetch (Wi-Fi is already connected when this runs)
// ------------------------------------------------------------

bool fetchWeatherData()
{
    if (WiFi.status() != WL_CONNECTED)
        return false;

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(8000);
    String url = "https://api.open-meteo.com/v1/forecast?latitude=37.9838&longitude=23.7275&current=temperature_2m,apparent_temperature,is_day,weather_code&daily=temperature_2m_min,temperature_2m_max,weather_code&timezone=auto&forecast_days=1";
    if (!http.begin(client, url))
        return false;

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK)
    {
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    String currentBlock = extractObjectString(payload, "current");
    String dailyBlock = extractObjectString(payload, "daily");
    if (currentBlock.length() == 0 || dailyBlock.length() == 0)
        return false;

    const bool hasRequiredFields =
        hasField(currentBlock, "temperature_2m") &&
        hasField(currentBlock, "apparent_temperature") &&
        hasField(currentBlock, "is_day") &&
        hasField(currentBlock, "weather_code") &&
        hasField(dailyBlock, "temperature_2m_min") &&
        hasField(dailyBlock, "temperature_2m_max");
    if (!hasRequiredFields)
        return false;

    // Parse into locals first so a bad response can never overwrite the last
    // good reading.
    float temp = readFloatFromObject(currentBlock, "temperature_2m");
    float feels = readFloatFromObject(currentBlock, "apparent_temperature");
    bool isDay = readIntFromObject(currentBlock, "is_day") == 1;
    int code = readIntFromObject(currentBlock, "weather_code");
    float low = readFirstArrayValue(dailyBlock, "temperature_2m_min");
    float high = readFirstArrayValue(dailyBlock, "temperature_2m_max");

    const bool valid =
        temp >= -90.0f && temp <= 70.0f &&
        feels >= -100.0f && feels <= 80.0f &&
        low >= -100.0f && low <= 80.0f &&
        high >= -100.0f && high <= 80.0f &&
        low <= high &&
        code >= 0 && code <= 99;
    if (!valid)
        return false;

    weatherTemp = temp;
    weatherFeelsLike = feels;
    weatherIsDay = isDay;
    weatherCode = code;
    weatherLow = low;
    weatherHigh = high;
    weatherCondition = weatherCodeToText(code);
    weatherUpdatedEpoch = wifiTimeSynced ? (long)time(nullptr) : 0;
    weatherLastUpdated = millis();
    weatherLoadedFromCache = false;
    weatherReady = true;

    weatherSaveCache();
    return true;
}

void requestWeatherFetch()
{
    weatherLoading = true;
    requestNet(NET_REQ_WEATHER);
}

void weatherAnimTick()
{
    static unsigned long last = 0;
    if (currentScreen != SCREEN_WEATHER || !weatherReady || weatherLoading || displaySleeping)
        return;
    if (millis() - last < 130)
        return;
    last = millis();
    weatherAnimFrame++;
    drawWeatherScreen(true); // only the icon animates -> push just its rows
}
