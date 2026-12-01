#include "missions.h"
#include <Preferences.h>
#include "globals.h"
#include "pet.h"
#include "wifitime.h"

// Pool of agent tasks. Each day a rotating handful is picked (see shuffleOrder); ids never
// change, because completion dates are stored per id. Text must stay <= ~30 chars to fit.
static const DailyMission DAILY_MISSIONS[] = {
    {0, "HYDRATION PROTOCOL", "Drink a glass of water."},
    {1, "OPERATION: MOVEMENT", "Walk or stretch 5 minutes."},
    {2, "RECHARGE, AGENT", "Take a short screen break."},
    {3, "INTELLIGENCE REPORT", "Write one line about today."},
    {4, "NIGHT PROTOCOL", "Set tomorrow's first priority."},
    {5, "AGENT BRIEFING", "Name one win from today."},
    {6, "COVERT RESET", "Take three slow breaths."},
    {7, "SIGNAL CHECK", "Spot one thing you missed."},
    {8, "GADGET INSPECTION", "Tidy one thing on your desk."},
    {9, "FIELD CONTACT", "Message someone you like."},
};

static constexpr uint8_t MISSION_POOL_SIZE = sizeof(DAILY_MISSIONS) / sizeof(DAILY_MISSIONS[0]);
static constexpr uint8_t NIGHT_MISSION_ID = 4;     // always the last task of the day
static constexpr uint8_t DAILY_MISSION_COUNT = 5;  // a short list: 4 random + the night protocol
static Preferences missionPrefs;
static uint8_t missionOrder[DAILY_MISSION_COUNT];
static uint8_t completedCount = 0;
static int missionDayKey = 0;
static bool initialized = false;

static int currentDayKey()
{
    if (!wifiTimeSynced || year < 2020 || month < 1 || month > 12 || day < 1 || day > 31)
        return 0;
    return year * 10000 + month * 100 + day;
}

static void shuffleOrder(uint32_t seed)
{
    // Shuffle the pool (minus the night protocol), keep the first few, and end the day with
    // NIGHT PROTOCOL. Seeded by the date so the day's order survives a reboot.
    uint8_t pool[MISSION_POOL_SIZE];
    uint8_t n = 0;
    for (uint8_t i = 0; i < MISSION_POOL_SIZE; i++)
        if (i != NIGHT_MISSION_ID)
            pool[n++] = i;

    for (int i = n - 1; i > 0; i--)
    {
        seed = seed * 1664525UL + 1013904223UL;
        int swapIndex = (seed >> 8) % (i + 1);
        uint8_t temp = pool[i];
        pool[i] = pool[swapIndex];
        pool[swapIndex] = temp;
    }

    for (uint8_t i = 0; i < DAILY_MISSION_COUNT - 1; i++)
        missionOrder[i] = pool[i];
    missionOrder[DAILY_MISSION_COUNT - 1] = NIGHT_MISSION_ID;
}

static void saveMissionState()
{
    missionPrefs.begin("missions", false);
    missionPrefs.putInt("day", missionDayKey);
    missionPrefs.putBytes("order", missionOrder, DAILY_MISSION_COUNT);
    missionPrefs.putUChar("done", completedCount);
    missionPrefs.end();
}

static void resetForDay(int dayKey)
{
    missionDayKey = dayKey;
    completedCount = 0;
    uint32_t seed = dayKey ? (uint32_t)dayKey : esp_random();
    shuffleOrder(seed);
    saveMissionState();
}

static void refreshMissionDay()
{
    int today = currentDayKey();
    if (today != 0 && today != missionDayKey)
        resetForDay(today);
}

void missionsInit()
{
    missionPrefs.begin("missions", true);
    missionDayKey = missionPrefs.getInt("day", 0);
    completedCount = missionPrefs.getUChar("done", 0);
    size_t orderBytes = missionPrefs.getBytes("order", missionOrder, DAILY_MISSION_COUNT);
    missionPrefs.end();

    if (orderBytes != DAILY_MISSION_COUNT || completedCount > DAILY_MISSION_COUNT)
        resetForDay(currentDayKey());
    initialized = true;
    refreshMissionDay();
}

const DailyMission *getActiveMission()
{
    if (!initialized)
        missionsInit();
    refreshMissionDay();
    if (completedCount >= DAILY_MISSION_COUNT)
        return nullptr;
    return &DAILY_MISSIONS[missionOrder[completedCount]];
}

uint8_t getDailyMissionCount()
{
    return DAILY_MISSION_COUNT;
}

uint8_t getCompletedMissionCount()
{
    if (!initialized)
        missionsInit();
    refreshMissionDay();
    return completedCount;
}

bool completeActiveMission()
{
    if (getActiveMission() == nullptr)
        return false;

    uint8_t missionId = missionOrder[completedCount];
    completedCount++;
    missionPrefs.begin("missions", false);
    missionPrefs.putUChar("done", completedCount);
    missionPrefs.putInt((String("date") + String(missionId)).c_str(), currentDayKey());
    missionPrefs.end();
    return true;
}