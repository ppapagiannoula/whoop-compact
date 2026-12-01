#pragma once

bool readTouch(int &x, int &y);
void processTouch(); // call every loop() — handles the whole down/move/up state machine
void handleSwipe(int startX, int startY, int endX, int endY);
void handleTap(int x, int y);
void handlePinTap(int x, int y);
void startTouchTask();

// Hold-repeat step on Settings > Display (called from the UI/main task).
void handleDisplayHold(int row, int dir);
