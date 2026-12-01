#pragma once
#include <Arduino.h>

struct DailyMission
{
    uint8_t id;
    const char *title;
    const char *description;
};

void missionsInit();
const DailyMission *getActiveMission();
uint8_t getDailyMissionCount();
uint8_t getCompletedMissionCount();
bool completeActiveMission();