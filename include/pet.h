#pragma once
#include <stdint.h>

// BLIP — the little companion on the Home screen.
// All of this runs on the UI/main task (same one that draws Home).

void petInit();
void petUpdate();
void drawPet();
bool petHit(int x, int y);
void petPet();
void petCelebrateMission();
uint32_t petExperience();
void petOnShake();
unsigned int petFrameDelayMs();
