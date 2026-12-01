#pragma once
#include <Arduino.h>

void i2cRecoverIfNeeded();
void i2cNoteSuccess(); // call while holding i2cMutex
void qmi8658Init();
bool readAccel(int16_t &ax, int16_t &ay, int16_t &az);
void updateDeviceOrientation();
void updateShake();
void updateStepCounter();
bool detectWakeDoubleTap();
void startImuTask();
