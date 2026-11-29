#pragma once
// Teensy 4.1 + GY-521 (MPU6050) → Uncanny Eyes gaze driver

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <MPU6050_tockn.h>

// ---------- Tuning (can be overridden from .ino) ----------
#ifndef IMU_I2C_CLOCK_HZ
#define IMU_I2C_CLOCK_HZ       400000UL
#endif
#ifndef IMU_FILTER_ALPHA
#define IMU_FILTER_ALPHA       0.98f
#endif
#ifndef FULL_SCALE_DEG
#define FULL_SCALE_DEG         30.0f
#endif
#ifndef OUT_SMOOTH
#define OUT_SMOOTH             0.20f
#endif
#ifndef SWAP_XY
#define SWAP_XY                false
#endif
#ifndef ROLL_SIGN
#define ROLL_SIGN              +1
#endif
#ifndef PITCH_SIGN
#define PITCH_SIGN             +1
#endif
#ifndef IMU_UPDATE_MIN_DT
#define IMU_UPDATE_MIN_DT      0.010f
#endif
#ifndef IMU_UPDATE_MAX_DT
#define IMU_UPDATE_MAX_DT      0.050f
#endif
#ifndef MOUNT_YAW_QUADRANT
#define MOUNT_YAW_QUADRANT     0       // 0=0°, 1=+90° CCW, 2=180°, 3=+90° CW
#endif

// Drift mitigation knobs
#ifndef STILL_GYRO_DPS
#define STILL_GYRO_DPS         1.5f
#endif
#ifndef STILL_ACCEL_DEV
#define STILL_ACCEL_DEV        0.12f
#endif
#ifndef GYRO_BIAS_BETA_PER_S
#define GYRO_BIAS_BETA_PER_S   0.02f
#endif
#ifndef DYNAMIC_ALPHA_STILL
#define DYNAMIC_ALPHA_STILL    0.96f
#endif
#ifndef OUTPUT_DEADBAND
#define OUTPUT_DEADBAND        1
#endif

// ---------- State ----------
static MPU6050 mpu(Wire);
static bool     imu_connected = false;
static uint32_t lastIMUms     = 0;

static float    filtPitch = 0.0f, filtRoll = 0.0f;
static float    zeroPitch = 0.0f, zeroRoll = 0.0f;

static float    biasGXR = 0.0f, biasGYR = 0.0f; // biases in ROTATED frame

static int16_t  imuEyeX = 512, imuEyeY = 512;

// ---------- API ----------
static inline bool    imuAvailable() { return imu_connected; }
static inline int16_t getIMUEyeX()   { return imuEyeX; }
static inline int16_t getIMUEyeY()   { return imuEyeY; }
static inline void    recenterIMU()  { zeroPitch = filtPitch; zeroRoll = filtRoll; }

static inline void recalibrateIMU(bool showSerial = true) {
  if (!imu_connected) return;
  if (showSerial) Serial.println("IMU: recalibrating gyro offsets...");
  mpu.calcGyroOffsets(true);
  if (showSerial) Serial.println("IMU: done.");
}

// ---------- Helpers ----------
static inline void rotateYaw90(float ax, float ay, float gx, float gy,
                               float &axr, float &ayr, float &gxr, float &gyr) {
  // n = 0: (ax, ay)    , (gx, gy)
  // n = 1: (-ay, ax)   , (-gy, gx)
  // n = 2: (-ax, -ay)  , (-gx,-gy)
  // n = 3: (ay, -ax)   , (gy, -gx)
  switch (MOUNT_YAW_QUADRANT & 3) {
    case 0: axr = ax;  ayr = ay;  gxr = gx;  gyr = gy;  break;
    case 1: axr = -ay; ayr = ax;  gxr = -gy; gyr = gx;  break;
    case 2: axr = -ax; ayr = -ay; gxr = -gx; gyr = -gy; break;
    default: axr = ay; ayr = -ax; gxr = gy;  gyr = -gx; break;
  }
}

// ---------- Implementation ----------
#ifndef IMU_I2C_ADDR
#define IMU_I2C_ADDR           0x68    // GY-521 with AD0 low (default)
#endif

static inline void initIMU() {
  Wire.begin();
  Wire.setClock(IMU_I2C_CLOCK_HZ);

  // Is an MPU6050 actually connected? If not, the sketch falls back to
  // eyes that move on their own instead of freezing in the center.
  Wire.beginTransmission(IMU_I2C_ADDR);
  if (Wire.endTransmission() != 0) {
    imu_connected = false;
    Serial.println("IMU: no MPU6050 found -- eyes will move on their own.");
    return;
  }

  Serial.println("IMU: init MPU6050 (GY-521)...");
  mpu.begin();
  delay(80);
  mpu.calcGyroOffsets(true);  // keep board steady

  imu_connected = true;
  lastIMUms = millis();
  filtPitch = filtRoll = zeroPitch = zeroRoll = 0.0f;
  biasGXR = biasGYR = 0.0f;
  imuEyeX = imuEyeY = 512;
  Serial.println("IMU: ready.");
}

static inline void updateIMU() {
  if (!imu_connected) return;

  const uint32_t now = millis();
  float dt = (now - lastIMUms) * 0.001f;
  if (dt < IMU_UPDATE_MIN_DT) return;
  if (dt > IMU_UPDATE_MAX_DT) dt = IMU_UPDATE_MIN_DT;
  lastIMUms = now;

  mpu.update();

  // Raw sensor
  const float ax = mpu.getAccX();
  const float ay = mpu.getAccY();
  const float az = mpu.getAccZ();
  const float gx = mpu.getGyroX();
  const float gy = mpu.getGyroY();

  // Rotate accel & gyro into the **mounted** frame
  float axr, ayr, gxr, gyr;
  rotateYaw90(ax, ay, gx, gy, axr, ayr, gxr, gyr);

  // Stillness test
  const float aNorm = sqrtf(axr*axr + ayr*ayr + az*az);
  const bool  still = (fabsf(gxr) < STILL_GYRO_DPS) &&
                      (fabsf(gyr) < STILL_GYRO_DPS) &&
                      (fabsf(aNorm - 1.0f) < STILL_ACCEL_DEV);

  // Learn gyro bias in rotated frame
  if (still) {
    float beta = GYRO_BIAS_BETA_PER_S * dt;
    if (beta < 0.0f) beta = 0.0f;
    if (beta > 0.2f) beta = 0.2f;
    biasGXR = (1.0f - beta) * biasGXR + beta * gxr;
    biasGYR = (1.0f - beta) * biasGYR + beta * gyr;
  }

  // Debiased gyro in rotated frame
  gxr -= biasGXR;
  gyr -= biasGYR;

  // Accel-only tilt (degrees) using rotated axes
  const float rollAcc  = atan2f(-axr, az) * 180.0f / PI;
  const float pitchAcc = atan2f( ayr, sqrtf(axr*axr + az*az) ) * 180.0f / PI;

  // Dynamic complementary alpha (more accel weight when still)
  float alpha = IMU_FILTER_ALPHA;
  if (still && DYNAMIC_ALPHA_STILL < alpha) alpha = DYNAMIC_ALPHA_STILL;

  // Complementary filter in rotated frame
  filtRoll  = alpha * (filtRoll  + gxr * dt) + (1.0f - alpha) * rollAcc;
  filtPitch = alpha * (filtPitch + gyr * dt) + (1.0f - alpha) * pitchAcc;

  // Apply user center & signs
  float roll  = ROLL_SIGN  * (filtRoll  - zeroRoll);
  float pitch = PITCH_SIGN * (filtPitch - zeroPitch);

  // Normalize to [-1..1]
  float nx = roll  / FULL_SCALE_DEG;
  float ny = pitch / FULL_SCALE_DEG;
  if (nx < -1.0f) nx = -1.0f; else if (nx > 1.0f) nx = 1.0f;
  if (ny < -1.0f) ny = -1.0f; else if (ny > 1.0f) ny = 1.0f;

  if (SWAP_XY) { float t = nx; nx = ny; ny = t; }

  // To 0..1023 (Y inverted)
  int16_t targetX = (int16_t)lroundf(512.0f + 512.0f * nx);
  int16_t targetY = (int16_t)lroundf(512.0f - 512.0f * ny);

  // Small deadband to kill micro-creep
  if (abs(targetX - imuEyeX) <= OUTPUT_DEADBAND) targetX = imuEyeX;
  if (abs(targetY - imuEyeY) <= OUTPUT_DEADBAND) targetY = imuEyeY;

  // Output smoothing
  imuEyeX = (int16_t)lroundf((1.0f - OUT_SMOOTH) * imuEyeX + OUT_SMOOTH * targetX);
  imuEyeY = (int16_t)lroundf((1.0f - OUT_SMOOTH) * imuEyeY + OUT_SMOOTH * targetY);
}
