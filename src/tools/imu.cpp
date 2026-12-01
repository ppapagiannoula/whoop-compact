#include "imu.h"
#include <Wire.h>
#include "config.h"
#include "globals.h"
#include "display.h"
#include "events.h"

int i2cErrorCount = 0;

void i2cRecoverIfNeeded()
{
  if (i2cMutex != nullptr)
    xSemaphoreTake(i2cMutex, portMAX_DELAY);

  i2cErrorCount++;
  if (i2cErrorCount > 8)
  {
    Serial.println("I2C bus stuck — resetting bus");
    Wire.end();
    delay(20);
    Wire.begin(TOUCH_SDA, TOUCH_SCL);
    Wire.setClock(400000);
    i2cErrorCount = 0;
  }

  if (i2cMutex != nullptr)
    xSemaphoreGive(i2cMutex);
}

void i2cNoteSuccess()
{
  i2cErrorCount = 0;
}

void qmi8658Init()
{
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(0x02);
  Wire.write(0x40); // enable address auto-increment
  Wire.endTransmission();

  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(0x03);
  Wire.write(0x04);
  Wire.endTransmission();

  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(0x08);
  Wire.write(0x01); // accelerometer only - the gyro was enabled but never read (wasted power)
  Wire.endTransmission();
}

bool readAccel(int16_t &ax, int16_t &ay, int16_t &az)
{
  if (i2cMutex != nullptr)
    xSemaphoreTake(i2cMutex, portMAX_DELAY);

  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0)
  {
    if (i2cMutex != nullptr)
      xSemaphoreGive(i2cMutex);
    i2cRecoverIfNeeded();
    return false;
  }

  Wire.requestFrom(QMI8658_ADDR, 6);
  if (Wire.available() < 6)
  {
    if (i2cMutex != nullptr)
      xSemaphoreGive(i2cMutex);
    i2cRecoverIfNeeded();
    return false;
  }
  i2cNoteSuccess();

  uint8_t d[6];
  for (int i = 0; i < 6; i++)
    d[i] = Wire.read();

  ax = (int16_t)(d[1] << 8 | d[0]);
  ay = (int16_t)(d[3] << 8 | d[2]);
  az = (int16_t)(d[5] << 8 | d[4]);
  if (i2cMutex != nullptr)
    xSemaphoreGive(i2cMutex);
  return true;
}

void updateDeviceOrientation()
{
  static unsigned long lastSample = 0;
  static int normalZSign = 0;
  static uint8_t invertedSamples = 0;
  static uint8_t uprightSamples = 0;
  static bool inverted = false;
  unsigned long now = millis();

  if (now - lastSample < 100 || now - bootTime < 1500)
    return;
  lastSample = now;

  int16_t ax, ay, az;
  if (!readAccel(ax, ay, az))
    return;

  if (normalZSign == 0)
  {
    if (abs(az) >= 12000)
      normalZSign = az > 0 ? 1 : -1;
    return;
  }

  long normalAxis = (long)az * normalZSign;
  if (!inverted)
  {
    uprightSamples = 0;
    if (normalAxis < -11000)
      invertedSamples++;
    else
      invertedSamples = 0;

    if (invertedSamples >= 4)
    {
      inverted = true;
      invertedSamples = 0;
      UiEvent event = {UI_EVENT_ORIENTATION, 0, 0, 0, 0, 1};
      postUiEvent(event);
    }
  }
  else
  {
    invertedSamples = 0;
    if (normalAxis > 7000)
      uprightSamples++;
    else
      uprightSamples = 0;

    if (uprightSamples >= 4)
    {
      inverted = false;
      uprightSamples = 0;
      UiEvent event = {UI_EVENT_ORIENTATION, 0, 0, 0, 0, 0};
      postUiEvent(event);
    }
  }
}

// ============================================================
// SHAKE DETECTION - 2 states (WHOA / PANIC)
// ============================================================

void updateShake()
{
  static unsigned long lastAccelSample = 0;

  if (touching)
    return;
  if (currentScreen == SCREEN_BREATHING)
    return;
  if (shakeActive)
    return;
  if (moodResponseActive)
    return;
  if (millis() < shakeCooldownUntil)
    return;
  if (millis() - lastAccelSample < 50)
    return;
  lastAccelSample = millis();

  if (millis() - bootTime < 1500)
    return; // sensor warm-up

  int16_t ax, ay, az;
  if (!readAccel(ax, ay, az))
    return;

  float mag = sqrt((float)ax * ax + (float)ay * ay + (float)az * az);
  float rawDeviation = fabs(mag - baselineMag);

  baselineMag += (mag - baselineMag) * 0.01f;

  float deviation = (rawDeviation > SHAKE_DEAD_ZONE) ? (rawDeviation - SHAKE_DEAD_ZONE) : 0;

  shakeEnergy *= 0.90f;
  if (deviation > shakeEnergy)
    shakeEnergy = deviation;

  // Single state now: either it's a real shake (WHOA) or it isn't.
  bool isShake = shakeEnergy > SHAKE_WHOA_THRESH;

  if (isShake)
  {
    consecutiveTierHits++;
  }
  else
  {
    consecutiveTierHits = 0;
  }

  if (consecutiveTierHits >= 2)
  {
    consecutiveTierHits = 0;
    shakeActive = true;
    shakeOverlayUntil = millis() + 1800;

    int meterPercent = constrain((int)map((long)shakeEnergy, 0, SHAKE_WHOA_THRESH + 15000, 0, 100), 0, 100);
    UiEvent event = {UI_EVENT_SHAKE, 0, 0, 0, 0, (int16_t)meterPercent};
    postUiEvent(event);

    Serial.println("SHAKE DETECTED");
    shakeEnergy = 0;
  }
}

bool detectWakeDoubleTap()
{
  static unsigned long lastSample = 0;
  static unsigned long lastTap = 0;
  static int tapCount = 0;
  unsigned long now = millis();

  if (!displaySleeping || now - lastSample < 35)
    return false;
  lastSample = now;

  if (now - lastTap > 700)
    tapCount = 0;

  int16_t ax, ay, az;
  if (!readAccel(ax, ay, az))
    return false;

  float magnitude = sqrt((float)ax * ax + (float)ay * ay + (float)az * az);
  float deviation = fabs(magnitude - baselineMag);
  baselineMag += (magnitude - baselineMag) * 0.02f;

  if (deviation > 7000 && now - lastTap > 120)
  {
    lastTap = now;
    tapCount++;
    if (tapCount >= 2)
    {
      tapCount = 0;
      return true;
    }
  }

  return false;
}

static void imuTask(void *)
{
  for (;;)
  {
    if (displaySleeping)
    {
      if (detectWakeDoubleTap())
      {
        UiEvent event = {UI_EVENT_WAKE_DOUBLE_TAP, 0, 0, 0, 0, 0};
        postUiEvent(event);
      }
    }
    else if (pinUnlocked)
    {
      updateDeviceOrientation();
      updateShake();
      updateStepCounter();
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void startImuTask()
{
  xTaskCreatePinnedToCore(imuTask, "imu-sensor", 4096, nullptr, 2, nullptr, 1);
}
