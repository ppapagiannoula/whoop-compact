#include "display.h"
#include "globals.h"
#include "config.h"
#include "missions.h"
#include "pet.h"
#include "steps.h"
#include <math.h>

static constexpr int SNAKE_GRID_SIZE = 8;
static constexpr int SNAKE_CELL_SIZE = 14;
static constexpr int SNAKE_GRID_LEFT = 64;
static constexpr int SNAKE_GRID_TOP = 82;
static constexpr int SNAKE_MAX_LENGTH = SNAKE_GRID_SIZE * SNAKE_GRID_SIZE;
static constexpr unsigned long SNAKE_STEP_MS = 240;

struct SnakeCell
{
    uint8_t x;
    uint8_t y;
};

static SnakeCell snakeBody[SNAKE_MAX_LENGTH];
static SnakeCell snakeFood{};
static int snakeLength = 3;
static int snakeDirectionX = 1;
static int snakeDirectionY = 0;
static int snakeScore = 0;
static bool snakeGameOver = false;
static bool snakePaused = false;
static unsigned long lastSnakeStep = 0;

// ============================================================
// TOOLS MENU SCREEN
// ============================================================

void drawToolsScreen()
{
    clearScreen();
    drawTopTitle("TOOLS");

    static const char *toolNames[] = {"TIMER", "STOPWATCH", "FLASH", "ACTIVITY", "SNAKE"};
    drawSelectableList(toolNames, TOOL_COUNT, selectedTool, LIST_START_Y, LIST_SPACING);

    sprite.pushSprite(0, 0);
}

// ------------------------------------------------------------
// Today's agent task. Not in any menu: opened from Home (swipe left / tap the header).
// Layout: a small progress strip, a pictogram, the task, and one COMPLETE button.
// ------------------------------------------------------------

// One segment per task: pink = done, bright = active, dim = still to come.
static void drawTaskProgress(uint8_t done, uint8_t total)
{
    if (total == 0)
        return;

    const int width = 136;
    const int gap = 3;
    const int segmentWidth = (width - gap * (total - 1)) / total;
    const int startX = 120 - (segmentWidth * total + gap * (total - 1)) / 2;
    const int y = 216;
    for (uint8_t i = 0; i < total; i++)
    {
        uint16_t col = (i < done) ? COL_PINK : (i == done ? COL_CHROME : COL_DIM);
        int x = startX + i * (segmentWidth + gap);
        sprite.fillRoundRect(x, y, segmentWidth, 5, 2, col);
    }
}

// Little pictogram per task id (ids are stable, see missions.cpp). Centred on (120, 92).
static void drawTaskIcon(uint8_t id)
{
    const uint16_t P = COL_PINK, C = COL_CHROME, B = COL_BG;
    switch (id)
    {
    case 0: // hydration: water drop
        sprite.fillTriangle(120, 76, 109, 95, 131, 95, P);
        sprite.fillCircle(120, 97, 11, P);
        sprite.fillCircle(115, 98, 2, C);
        break;
    case 1: // movement: walking figure
        sprite.fillCircle(122, 78, 4, P);
        for (int o = 0; o < 2; o++)
        {
            sprite.drawLine(121 + o, 83, 119 + o, 98, P);
            sprite.drawLine(119 + o, 98, 112 + o, 108, P);
            sprite.drawLine(119 + o, 98, 127 + o, 108, P);
            sprite.drawLine(120 + o, 87, 112 + o, 93, C);
            sprite.drawLine(120 + o, 87, 128 + o, 91, C);
        }
        break;
    case 2: // recharge: battery with a bolt
        sprite.drawRoundRect(103, 82, 32, 20, 3, C);
        sprite.fillRect(135, 88, 3, 8, C);
        sprite.fillRect(106, 85, 22, 14, P);
        sprite.fillTriangle(123, 83, 114, 94, 121, 94, B);
        sprite.fillTriangle(117, 90, 126, 90, 118, 101, B);
        break;
    case 3: // report: notepad + pencil
        sprite.drawRoundRect(104, 76, 28, 32, 3, C);
        sprite.drawFastHLine(109, 85, 18, P);
        sprite.drawFastHLine(109, 92, 18, P);
        sprite.drawFastHLine(109, 99, 10, P);
        sprite.drawLine(130, 102, 139, 86, P);
        sprite.drawLine(131, 102, 140, 86, P);
        break;
    case 4: // night: moon + stars
        sprite.fillCircle(117, 92, 15, P);
        sprite.fillCircle(125, 86, 13, B);
        sprite.fillCircle(134, 80, 1, C);
        sprite.fillCircle(139, 92, 1, C);
        sprite.fillCircle(132, 102, 1, C);
        break;
    case 5: // briefing: medal
        sprite.fillTriangle(110, 99, 118, 101, 112, 113, C);
        sprite.fillTriangle(130, 99, 122, 101, 128, 113, C);
        sprite.fillCircle(120, 90, 12, P);
        sprite.drawCircle(120, 90, 8, B);
        sprite.fillCircle(120, 90, 3, B);
        break;
    case 6: // covert reset: breathing rings
        sprite.drawCircle(120, 92, 17, C);
        sprite.drawCircle(120, 92, 12, P);
        sprite.fillCircle(120, 92, 6, P);
        break;
    case 7: // signal check: magnifier
        sprite.drawCircle(116, 88, 12, P);
        sprite.drawCircle(116, 88, 11, P);
        for (int o = 0; o < 2; o++)
            sprite.drawLine(125 + o, 97, 136 + o, 108, C);
        break;
    case 8: // gadget inspection: gear
        for (int k = 0; k < 8; k++)
        {
            float r = k * PI / 4.0f;
            sprite.fillCircle(120 + (int)(cosf(r) * 14), 92 + (int)(sinf(r) * 14), 3, P);
        }
        sprite.fillCircle(120, 92, 11, P);
        sprite.fillCircle(120, 92, 5, B);
        break;
    default: // field contact: speech bubble
        sprite.fillRoundRect(104, 78, 32, 22, 5, P);
        sprite.fillTriangle(112, 99, 121, 99, 110, 110, P);
        sprite.fillCircle(113, 89, 2, B);
        sprite.fillCircle(120, 89, 2, B);
        sprite.fillCircle(127, 89, 2, B);
        break;
    }
}

void drawMissionsScreen(bool justCompleted)
{
    clearScreen();

    const DailyMission *mission = getActiveMission();
    uint8_t completed = getCompletedMissionCount();
    uint8_t total = getDailyMissionCount();

    drawTaskProgress(completed, total);

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("DAILY ASSIGNMENT", 120, 38);

    if (mission != nullptr)
    {
        char missionNumber[20];
        snprintf(missionNumber, sizeof(missionNumber), "MISSION %03u", completed + 1);
        sprite.setTextColor(COL_PINK, COL_BG);
        sprite.drawString(missionNumber, 120, 54);

        drawTaskIcon(mission->id);

        sprite.setTextColor(COL_TEXT, COL_BG);
        sprite.drawString(mission->title, 120, 124); // drawn twice, 1px apart = bold
        sprite.drawString(mission->title, 121, 124);
        sprite.setTextColor(COL_CHROME, COL_BG);
        sprite.drawString(mission->description, 120, 140);

        sprite.fillRoundRect(55, 152, 130, 28, 8, COL_PINK);
        sprite.setTextColor(COL_BG, COL_PINK);
        sprite.drawString("COMPLETE", 120, 166);
    }
    else
    {
        sprite.setTextColor(COL_PINK, COL_BG);
        sprite.drawString("ALL CLEAR, AGENT", 120, 54);
        for (int o = 0; o < 3; o++) // big check mark
        {
            sprite.drawLine(103, 92 + o, 114, 104 + o, COL_PINK);
            sprite.drawLine(114, 104 + o, 139, 76 + o, COL_PINK);
        }
        sprite.setTextColor(COL_TEXT, COL_BG);
        sprite.drawString("ALL ASSIGNMENTS DONE", 120, 124);
        sprite.drawString("ALL ASSIGNMENTS DONE", 121, 124);
        sprite.setTextColor(COL_CHROME, COL_BG);
        sprite.drawString("Next briefing tomorrow.", 120, 140);
        drawHeart(120, 166, 12, COL_PINK);
    }

    sprite.setTextColor(justCompleted ? COL_PINK : COL_DIM, COL_BG);
    if (justCompleted)
    {
        // Instant feedback (no blocking delay); BLIP is hopping on Home when you swipe back.
        sprite.drawString("WELL DONE!  +1 XP", 112, 198);
        drawHeart(170, 197, 5, COL_PINK);
    }
    else
        sprite.drawString(String(completed) + "/" + String(total) + " DONE   XP " + String(petExperience()), 120, 198);
    sprite.pushSprite(0, 0);
}

// ============================================================
// TIMER SCREEN
// ============================================================
// The ring geometry never changes, so compute the 60x(on/off) line endpoints once instead
// of 240 sinf/cosf calls on every redraw.
struct TickGeom
{
    int16_t xOn, yOn, xOff, yOff, xOut, yOut;
};
static TickGeom tickGeom[60];
static bool tickGeomReady = false;

static void drawTickRing(int lit)
{
    if (!tickGeomReady)
    {
        for (int i = 0; i < 60; i++)
        {
            float a = (-90.0f + i * 6.0f) * PI / 180.0f;
            float c = cosf(a), sn = sinf(a);
            tickGeom[i].xOn = 120 + (int)(c * 105);
            tickGeom[i].yOn = 120 + (int)(sn * 105);
            tickGeom[i].xOff = 120 + (int)(c * 109);
            tickGeom[i].yOff = 120 + (int)(sn * 109);
            tickGeom[i].xOut = 120 + (int)(c * 114);
            tickGeom[i].yOut = 120 + (int)(sn * 114);
        }
        tickGeomReady = true;
    }

    for (int i = 0; i < 60; i++)
    {
        const TickGeom &g = tickGeom[i];
        bool on = i < lit;
        sprite.drawLine(on ? g.xOn : g.xOff, on ? g.yOn : g.yOff, g.xOut, g.yOut,
                        on ? COL_PINK : COL_DIM);
    }
}

void drawTimerScreen()
{
    clearScreen();
    drawTopTitle("TIMER");

    sprite.setTextDatum(MC_DATUM);

    // Display time remaining
    unsigned long timeRemaining = timerDuration;
    if (timerRunning)
    {
        unsigned long elapsed = millis() - timerStartTime;
        timeRemaining = (elapsed < timerDuration) ? (timerDuration - elapsed) : 0;
    }

    // Countdown ring: ticks switch off as time runs out
    if (timerDuration > 0)
        drawTickRing((int)((timeRemaining * 60UL + timerDuration - 1) / timerDuration));

    int minutes = timeRemaining / 60000;
    int seconds = (timeRemaining % 60000) / 1000;

    sprite.setTextSize(3);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(String(minutes) + ":" + (seconds < 10 ? "0" : "") + String(seconds), 120, 110);

    if (!timerRunning)
    {
        sprite.setTextSize(1);
        sprite.setTextColor(COL_DIM, COL_BG);
        sprite.drawString("TAP TIME TO CHANGE", 120, 138);
    }

    drawStartStopButton(timerRunning);

    sprite.pushSprite(0, 0);
}

void drawTimerAlert()
{
    clearScreen();

    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(TFT_RED, COL_BG);
    sprite.drawString("!! WOOHP ALERT !!", 120, 80);

    sprite.setTextSize(2);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString("TIME'S UP", 120, 125);

    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("TAP TO DISMISS", 120, 160);

    sprite.pushSprite(0, 0);
}

// ============================================================
// STOPWATCH SCREEN
// ============================================================

void drawStopwatchScreen()
{
    clearScreen();
    drawTopTitle("STOPWATCH");

    sprite.setTextDatum(MC_DATUM);

    // Display elapsed time
    unsigned long elapsedTime = stopwatchElapsedMs;
    if (stopwatchRunning)
    {
        elapsedTime += millis() - stopwatchStartTime;
    }

    drawTickRing(0);
    float orbit = ((-90.0f) + (elapsedTime % 60000UL) * 360.0f / 60000.0f) * PI / 180.0f;
    sprite.fillCircle(120 + (int)(cosf(orbit) * 109), 120 + (int)(sinf(orbit) * 109), 4, COL_PINK);

    int minutes = elapsedTime / 60000;
    int seconds = (elapsedTime % 60000) / 1000;
    int centis = (elapsedTime % 1000) / 10;

    sprite.setTextSize(2);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(
        String(minutes) + ":" +
            (seconds < 10 ? "0" : "") + String(seconds) + "." +
            (centis < 10 ? "0" : "") + String(centis),
        120, 110);

    if (!stopwatchRunning && stopwatchElapsedMs > 0)
    {
        sprite.setTextSize(1);
        sprite.setTextColor(COL_DIM, COL_BG);
        sprite.drawString("TAP TIME TO RESET", 120, 134);
    }

    drawStartStopButton(stopwatchRunning);
    sprite.pushSprite(0, 0);
}

// ============================================================
// FLASHLIGHT
// ============================================================

void drawFlashScreen()
{
    tft.fillScreen(TFT_WHITE);
}

// ============================================================
// SPY SCANNER
// ============================================================

void drawScanScreen(bool animFrameOnly)
{
    static uint32_t bandToken = 0;
    bool wiped = clearScreen();
    drawTopTitle("ACTIVITY");

    int cx = SCAN_CENTER_X, cy = SCAN_CENTER_Y, r = SCAN_RADIUS;

    // Range rings
    sprite.drawCircle(cx, cy, r, COL_DIM);
    sprite.drawCircle(cx, cy, r * 2 / 3, COL_DIM);
    sprite.drawCircle(cx, cy, r / 3, COL_DIM);
    sprite.drawLine(cx - r, cy, cx + r, cy, COL_DIM);
    sprite.drawLine(cx, cy - r, cx, cy + r, COL_DIM);

    for (int i = 8; i >= 1; i--)
    {
        float trailAngle = (scanAngle - i * 5) * PI / 180.0;
        int tx = cx + (int)(cos(trailAngle) * r);
        int ty = cy + (int)(sin(trailAngle) * r);
        sprite.drawLine(cx, cy, tx, ty, COL_PURPLE);
    }
    float rad = scanAngle * PI / 180.0;
    int ex = cx + (int)(cos(rad) * r);
    int ey = cy + (int)(sin(rad) * r);
    sprite.drawLine(cx, cy, ex, ey, COL_PINK);

    unsigned long now = millis();
    for (int i = 0; i < SCAN_MAX_BLIPS; i++)
    {
        if (scanBlipActive[i] && now - scanBlipTime[i] < 1500)
        {
            sprite.fillCircle(scanBlipX[i], scanBlipY[i], 3, COL_PINK);
        }
    }

    uint32_t steps = getStepCount();
    int progress = steps >= DAILY_STEP_GOAL ? 100 : (int)(steps * 100UL / DAILY_STEP_GOAL);
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(2);
    sprite.setTextColor(COL_TEXT, COL_BG);
    sprite.drawString(String(steps), 120, 177);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("STEPS TODAY", 120, 196);
    sprite.setTextColor(COL_PINK, COL_BG);
    sprite.drawString(String(progress) + "% OF 6,000", 120, 211);

    // Title and everything outside the radar never change between sweep frames.
    bool bandOk = bandPushAllowed(bandToken, wiped);
    if (animFrameOnly && bandOk)
        pushSpriteRows(SCAN_BAND_Y0, SCAN_BAND_Y1);
    else
        sprite.pushSprite(0, 0);
}

static void spawnSnakeFood()
{
    SnakeCell emptyCells[SNAKE_MAX_LENGTH];
    int emptyCount = 0;
    for (int y = 0; y < SNAKE_GRID_SIZE; y++)
    {
        for (int x = 0; x < SNAKE_GRID_SIZE; x++)
        {
            bool occupied = false;
            for (int i = 0; i < snakeLength; i++)
            {
                if (snakeBody[i].x == x && snakeBody[i].y == y)
                {
                    occupied = true;
                    break;
                }
            }
            if (!occupied)
                emptyCells[emptyCount++] = {(uint8_t)x, (uint8_t)y};
        }
    }

    if (emptyCount == 0)
    {
        snakeGameOver = true;
        return;
    }
    snakeFood = emptyCells[random(emptyCount)];
}

void startSnakeGame()
{
    snakeLength = 3;
    snakeBody[0] = {4, 3};
    snakeBody[1] = {3, 3};
    snakeBody[2] = {2, 3};
    snakeDirectionX = 1;
    snakeDirectionY = 0;
    snakeScore = 0;
    snakePaused = false;
    snakeGameOver = false;
    lastSnakeStep = millis();
    spawnSnakeFood();
    currentScreen = SCREEN_SNAKE;
    drawSnakeScreen();
}

void setSnakeDirection(int dx, int dy)
{
    if (snakePaused || snakeGameOver)
        return;
    if (dx == -snakeDirectionX && dy == -snakeDirectionY)
        return;
    snakeDirectionX = dx;
    snakeDirectionY = dy;
}

void handleSnakeTap(int x, int y)
{
    if (x < 112 && y >= 196)
    {
        currentScreen = SCREEN_TOOLS;
        drawToolsScreen();
        return;
    }
    if (snakeGameOver)
    {
        startSnakeGame();
        return;
    }
    snakePaused = !snakePaused;
    drawSnakeScreen();
}

void updateSnakeGame()
{
    if (currentScreen != SCREEN_SNAKE || snakeGameOver || snakePaused || displaySleeping)
        return;

    unsigned long now = millis();
    if (now - lastSnakeStep < SNAKE_STEP_MS)
        return;
    lastSnakeStep = now;

    int nextX = snakeBody[0].x + snakeDirectionX;
    int nextY = snakeBody[0].y + snakeDirectionY;
    if (nextX < 0 || nextX >= SNAKE_GRID_SIZE ||
        nextY < 0 || nextY >= SNAKE_GRID_SIZE)
    {
        snakeGameOver = true;
        drawSnakeScreen();
        return;
    }

    SnakeCell next = {(uint8_t)nextX, (uint8_t)nextY};
    bool eating = next.x == snakeFood.x && next.y == snakeFood.y;
    int checkLength = eating ? snakeLength : snakeLength - 1;
    for (int i = 0; i < checkLength; i++)
    {
        if (snakeBody[i].x == next.x && snakeBody[i].y == next.y)
        {
            snakeGameOver = true;
            drawSnakeScreen();
            return;
        }
    }

    if (eating && snakeLength < SNAKE_MAX_LENGTH)
    {
        snakeLength++;
        snakeScore++;
    }
    for (int i = snakeLength - 1; i > 0; i--)
        snakeBody[i] = snakeBody[i - 1];
    snakeBody[0] = next;
    if (eating)
        spawnSnakeFood();
    drawSnakeScreen();
}

void drawSnakeScreen()
{
    clearScreen();
    drawTopTitle("SNAKE");
    sprite.setTextDatum(MC_DATUM);
    sprite.setTextSize(1);
    sprite.setTextColor(COL_CHROME, COL_BG);
    sprite.drawString("SCORE " + String(snakeScore), 120, 71);

    sprite.drawRect(SNAKE_GRID_LEFT - 1, SNAKE_GRID_TOP - 1,
                    SNAKE_GRID_SIZE * SNAKE_CELL_SIZE + 2,
                    SNAKE_GRID_SIZE * SNAKE_CELL_SIZE + 2, COL_DIM);
    sprite.fillCircle(SNAKE_GRID_LEFT + snakeFood.x * SNAKE_CELL_SIZE + SNAKE_CELL_SIZE / 2,
                      SNAKE_GRID_TOP + snakeFood.y * SNAKE_CELL_SIZE + SNAKE_CELL_SIZE / 2,
                      4, TFT_RED);

    for (int i = 0; i < snakeLength; i++)
    {
        int x = SNAKE_GRID_LEFT + snakeBody[i].x * SNAKE_CELL_SIZE;
        int y = SNAKE_GRID_TOP + snakeBody[i].y * SNAKE_CELL_SIZE;
        sprite.fillRoundRect(x + 2, y + 2, SNAKE_CELL_SIZE - 4,
                             SNAKE_CELL_SIZE - 4, 3,
                             i == 0 ? COL_PINK : COL_CHROME);
    }

    if (snakeGameOver || snakePaused)
    {
        sprite.fillRoundRect(66, 110, 108, 36, 4, COL_BG);
        sprite.drawRoundRect(66, 110, 108, 36, 4, COL_PINK);
        sprite.setTextColor(COL_PINK, COL_BG);
        sprite.drawString(snakeGameOver ? "GAME OVER" : "PAUSED", 120, 121);
        sprite.setTextColor(COL_DIM, COL_BG);
        sprite.drawString(snakeGameOver ? "TAP TO RESTART" : "TAP TO RESUME", 120, 136);
    }

    sprite.setTextColor(COL_DIM, COL_BG);
    sprite.setTextDatum(MC_DATUM);
    sprite.drawString("EXIT <", 78, 210);
    sprite.drawString("TAP PAUSE", 154, 210);
    sprite.pushSprite(0, 0);
}
