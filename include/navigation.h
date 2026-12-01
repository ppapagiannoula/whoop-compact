#pragma once

#include "globals.h"

void renderCurrentScreen();
void navigateTo(Screen screen);
void navigateBack();
void showPhoneNotificationAlert();
void dismissPhoneNotificationAlert();
void setUpsideDownAlert(bool inverted);
