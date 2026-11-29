// ------------ Project options ------------
#define USE_ASYNC_UPDATES
// #define DEBUG_ST7789
// #define DEBUG_MEMORY
#define BUTTON_ISR 7
#define USE_IMU

// ---- IMU tuning (override BEFORE including the IMU header) ----
#define FULL_SCALE_DEG       22.0f   // smaller = more responsive
#define OUT_SMOOTH           0.25f   // higher = snappier
#define IMU_FILTER_ALPHA     0.98f   // base gyro weight

// Mounting: rotate the sensor axes around Z by 0/90/180/270 degrees.
// 0=0°, 1=90° CCW, 2=180°, 3=90° CW. Start with 1 for GY-521 typical mount.
#define MOUNT_YAW_QUADRANT   1

// Leave these at +1 now that yaw is handled above.
// Flip only if you still want to invert an axis after yaw is set.
#define ROLL_SIGN            +1
#define PITCH_SIGN           +1
// #define SWAP_XY           true  // rarely needed with yaw set

// Drift mitigation (safe defaults; header uses them)
#define STILL_GYRO_DPS         1.5f
#define STILL_ACCEL_DEV        0.12f
#define GYRO_BIAS_BETA_PER_S   0.02f
#define DYNAMIC_ALPHA_STILL    0.96f
#define OUTPUT_DEADBAND        1

// ------------ Libraries ------------
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <GC9A01A_t3n.h>
#include <Wire.h>
#include <math.h>

// Use the IMU header tab
#include "imu_mpu6050_tockn_teensy41.h"

// ------------ Display & config scaffold ------------
typedef struct { int8_t cs, dc, mosi, sck, rst, wink; uint8_t rotation, init_option; } eyeInfo_t;
typedef GC9A01A_t3n displayType;
#define DISPLAY_SIZE 240

#include "config.h"

#define RGBColor(r, g, b) GC9A01A_t3n::Color565(r, g, b)

// Blink state
#define NOBLINK 0
#define ENBLINK 1
#define DEBLINK 2
typedef struct { uint8_t state; uint32_t duration, startTime; } eyeBlink;

#define NUM_EYES (sizeof eyeInfo / sizeof eyeInfo[0])
struct { displayType *display; eyeBlink blink; } eye[NUM_EYES];

uint32_t startTime;

// -------------------- setup ----------------------------------------------
void setup(void) {
  uint8_t e;
  Serial.begin(115200);
  while (!Serial && millis() < 2000 );
  delay(200);
  Serial.println("Init");

  randomSeed(analogRead(A3));

  initIMU();   // IMU init from header

#ifdef DISPLAY_BACKLIGHT
  pinMode(DISPLAY_BACKLIGHT, OUTPUT);
  digitalWrite(DISPLAY_BACKLIGHT, LOW);
#endif

  for (e = 0; e < NUM_EYES; e++) {
    eye[e].display = new displayType(eyeInfo[e].cs, eyeInfo[e].dc, eyeInfo[e].rst,
                                     eyeInfo[e].mosi, eyeInfo[e].sck);
    eye[e].blink.state = NOBLINK;
    if (eyeInfo[e].cs >= 0) { pinMode(eyeInfo[e].cs, OUTPUT); digitalWrite(eyeInfo[e].cs, HIGH); }
    if (eyeInfo[e].wink >= 0) pinMode(eyeInfo[e].wink, INPUT_PULLUP);
  }
#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
  pinMode(BLINK_PIN, INPUT_PULLUP);
#endif

#if defined(DISPLAY_RESET) && (DISPLAY_RESET >= 0)
  pinMode(DISPLAY_RESET, OUTPUT);
  digitalWrite(DISPLAY_RESET, LOW);  delay(1);
  digitalWrite(DISPLAY_RESET, HIGH); delay(50);
#endif

  for (e = 0; e < NUM_EYES; e++) {
    eye[e].display->begin();
    eye[e].display->setRotation(eyeInfo[e].rotation);
  }

  // Mirror first display in X
  const uint8_t mirrorTFT[]  = { 0x8, 0x20, 0x40, 0xE0 };
  eye[0].display->sendCommand(GC9A01A_MADCTL, &mirrorTFT[eyeInfo[0].rotation & 3], 1);

#ifdef DISPLAY_BACKL IGHT
  analogWrite(DISPLAY_BACKLIGHT, BACKLIGHT_MAX);
#endif
  for (e = 0; e < NUM_EYES; e++) {
    if (!eye[e].display->useFrameBuffer(1)) Serial.printf("%d: Use Frame Buffer failed\n", e);
  }

  startTime = millis();
}

// -------------------- drawEye --------------------------------------------
SPISettings settings(SPI_FREQ, MSBFIRST, SPI_MODE0);

void drawEye(uint8_t e, uint16_t iScale, uint16_t scleraX, uint16_t scleraY, uint8_t uT, uint8_t lT) {
  uint8_t  screenX, screenY;
  uint16_t scleraXsave;
  int16_t  irisX, irisY;
  uint16_t p, a;
  uint32_t d;

  uint32_t irisThreshold = (DISPLAY_SIZE * (1023 - iScale) + 512) / 1024;
  uint32_t irisScale     = IRIS_MAP_HEIGHT * 65536 / irisThreshold;

  scleraXsave = scleraX;
  irisY       = scleraY - (SCLERA_HEIGHT - IRIS_HEIGHT) / 2;

  for (screenY = 0; screenY < SCREEN_HEIGHT; screenY++, scleraY++, irisY++) {
    scleraX = scleraXsave;
    irisX   = scleraXsave - (SCLERA_WIDTH - IRIS_WIDTH) / 2;
    for (screenX = 0; screenX < SCREEN_WIDTH; screenX++, scleraX++, irisX++) {
      if ((lower[screenY][screenX] <= lT) || (upper[screenY][screenX] <= uT)) {
        p = 0;
      } else if ((irisY < 0) || (irisY >= IRIS_HEIGHT) || (irisX < 0) || (irisX >= IRIS_WIDTH)) {
        p = sclera[scleraY][scleraX];
      } else {
        p = polar[irisY][irisX];
        d = p & 0x7F;
        if (d < irisThreshold) {
          d = d * irisScale / 65536;
          a = (IRIS_MAP_WIDTH * (p >> 7)) / 512;
          p = iris[d][a];
        } else {
          p = sclera[scleraY][scleraX];
        }
      }
      eye[e].display->drawPixel(screenX, screenY, p);
    }
  }

#if defined(USE_ASYNC_UPDATES)
  if (!eye[e].display->updateScreenAsync()) Serial.printf("%d : updateScreenAsync FAILED\n", e);
#else
  eye[e].display->updateScreen();
#endif
}

// -------------------- animation ------------------------------------------
const uint8_t ease[] PROGMEM = {
  0,0,0,0,0,0,0,1,1,1,1,1,2,2,2,3,3,3,4,4,4,5,5,6,6,7,7,8,9,9,10,10,
  11,12,12,13,14,15,15,16,17,18,18,19,20,21,22,23,24,25,26,27,27,28,29,30,31,33,34,35,36,37,38,39,
  40,41,42,44,45,46,47,48,50,51,52,53,54,56,57,58,60,61,62,63,65,66,67,69,70,72,73,74,76,77,78,80,
  81,83,84,85,87,88,90,91,93,94,96,97,98,100,101,103,104,106,107,109,110,112,113,115,116,118,119,121,122,124,125,127,
  128,130,131,133,134,136,137,139,140,142,143,145,146,148,149,151,152,154,155,157,158,159,161,162,164,165,167,168,170,171,172,174,
  175,177,178,179,181,182,183,185,186,188,189,190,192,193,194,195,197,198,199,201,202,203,204,205,207,208,209,210,211,213,214,215,
  216,217,218,219,220,221,222,224,225,226,227,228,228,229,230,231,232,233,234,235,236,237,237,238,239,240,240,241,242,243,243,244,
  245,245,246,246,247,248,248,249,249,250,250,251,251,251,252,252,252,253,253,253,254,254,254,254,254,255,255,255,255,255,255,255
};

#ifdef AUTOBLINK
uint32_t timeOfLastBlink = 0L, timeToNextBlink = 0L;
#endif

void frame(uint16_t iScale) {
  static uint32_t frames   = 0;
  static uint8_t  eyeIndex = 0;
  int16_t         eyeX, eyeY;

  if (++eyeIndex >= NUM_EYES) eyeIndex = 0;
#if defined(USE_ASYNC_UPDATES)
  elapsedMillis emWait = 0;
  while (eye[eyeIndex].display->asyncUpdateActive() && (emWait < 1000)) ;
#endif

  uint32_t t = micros();
  if (!(++frames & 255)) {
    uint32_t elapsed = (millis() - startTime) / 1000;
    if (elapsed) Serial.println(frames / elapsed);
  }

#ifdef USE_IMU
  updateIMU();
  eyeX = getIMUEyeX();   // 0..1023
  eyeY = getIMUEyeY();   // 0..1023
#else
  static int16_t  eyeOldX=512, eyeOldY=512, eyeNewX=512, eyeNewY=512;
  static uint32_t eyeMoveStartTime = 0L; static int32_t eyeMoveDuration = 0L;
  static boolean  eyeInMotion=false;
  int32_t dt = t - eyeMoveStartTime;
  if (eyeInMotion) {
    if (dt >= eyeMoveDuration) { eyeInMotion=false; eyeMoveDuration=random(3000000);
      eyeMoveStartTime=t; eyeX=eyeOldX=eyeNewX; eyeY=eyeOldY=eyeNewY; }
    else { int16_t e = ease[255 * dt / eyeMoveDuration] + 1;
      eyeX = eyeOldX + (((eyeNewX - eyeOldX) * e) / 256);
      eyeY = eyeOldY + (((eyeNewY - eyeOldY) * e) / 256); }
  } else {
    eyeX=eyeOldX; eyeY=eyeOldY;
    if (dt > eyeMoveDuration) {
      int16_t dx,dy; uint32_t d; do {
        eyeNewX=random(1024); eyeNewY=random(1024);
        dx=(eyeNewX*2)-1023; dy=(eyeNewY*2)-1023;
      } while ((d=(dx*dx+dy*dy))>(1023*1023));
      eyeMoveDuration=random(72000,144000); eyeMoveStartTime=t; eyeInMotion=true;
    }
  }
#endif

#ifdef AUTOBLINK
  if ((t - timeOfLastBlink) >= timeToNextBlink) {
    timeOfLastBlink = t;
    uint32_t blinkDuration = random(36000, 72000);
    for (uint8_t e = 0; e < NUM_EYES; e++) {
      if (eye[e].blink.state == NOBLINK) {
        eye[e].blink.state=ENBLINK; eye[e].blink.startTime=t; eye[e].blink.duration=blinkDuration;
      }
    }
    timeToNextBlink = blinkDuration * 3 + random(4000000);
  }
#endif

  if (eye[eyeIndex].blink.state) {
    if ((t - eye[eyeIndex].blink.startTime) >= eye[eyeIndex].blink.duration) {
      bool held=false;
#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
      held = held || (digitalRead(BLINK_PIN) == LOW);
#endif
      if (eyeInfo[eyeIndex].wink >= 0) held = held || (digitalRead(eyeInfo[eyeIndex].wink) == LOW);
      if ((eye[eyeIndex].blink.state == ENBLINK) && held) {
        // stay ENBLINK
      } else {
        if (++eye[eyeIndex].blink.state > DEBLINK) {
          eye[eyeIndex].blink.state = NOBLINK;
        } else {
          eye[eyeIndex].blink.duration *= 2;
          eye[eyeIndex].blink.startTime = t;
        }
      }
    }
  } else {
#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
    if (digitalRead(BLINK_PIN) == LOW) {
      uint32_t blinkDuration = random(36000, 72000);
      for (uint8_t e = 0; e < NUM_EYES; e++) if (eye[e].blink.state == NOBLINK) {
        eye[e].blink.state=ENBLINK; eye[e].blink.startTime=t; eye[e].blink.duration=blinkDuration;
      }
    } else
#endif
    if ((eyeInfo[eyeIndex].wink >= 0) && (digitalRead(eyeInfo[eyeIndex].wink) == LOW)) {
      eye[eyeIndex].blink.state = ENBLINK;
      eye[eyeIndex].blink.startTime = t;
      eye[eyeIndex].blink.duration  = random(45000, 90000);
    }
  }

  // Map gaze to pixels and render
  int16_t eyeXpx = map(eyeX, 0, 1023, 0, SCLERA_WIDTH  - DISPLAY_SIZE);
  int16_t eyeYpx = map(eyeY, 0, 1023, 0, SCLERA_HEIGHT - DISPLAY_SIZE);
  if (eyeIndex == 1) eyeXpx = (SCLERA_WIDTH - DISPLAY_SIZE) - eyeXpx;
  if (NUM_EYES > 1) eyeXpx += 4;
  if (eyeXpx > (SCLERA_WIDTH - DISPLAY_SIZE)) eyeXpx = (SCLERA_WIDTH - DISPLAY_SIZE);

  static uint16_t uThreshold = DISPLAY_SIZE; uint16_t lThreshold, n;
#ifdef TRACKING
  int16_t sampleX = SCLERA_WIDTH  / 2 - (eyeXpx / 2);
  int16_t sampleY = SCLERA_HEIGHT / 2 - (eyeYpx + IRIS_HEIGHT / 4);
  if (sampleY < 0) n = 0;
  else             n = (upper[sampleY][sampleX] + upper[sampleY][SCREEN_WIDTH - 1 - sampleX]) / 2;
  uThreshold = (uThreshold * 3 + n) / 4; lThreshold = 254 - uThreshold;
#else
  uThreshold = lThreshold = 0;
#endif

  if (eye[eyeIndex].blink.state) {
    uint32_t s = (t - eye[eyeIndex].blink.startTime);
    if (s >= eye[eyeIndex].blink.duration) s = 255; else s = 255 * s / eye[eyeIndex].blink.duration;
    s = (eye[eyeIndex].blink.state == DEBLINK) ? 1 + s : 256 - s;
    n = (uThreshold * s + 254 * (257 - s)) / 256;
    lThreshold = (lThreshold * s + 254 * (257 - s)) / 256;
  } else {
    n = uThreshold;
  }

  drawEye(eyeIndex, iScale, eyeXpx, eyeYpx, n, lThreshold);
}

// AUTONOMOUS IRIS (if no LIGHT_PIN) ---------------------------------------
#if !defined(LIGHT_PIN) || (LIGHT_PIN < 0)
uint16_t oldIris = (IRIS_MIN + IRIS_MAX) / 2, newIris;
void split(int16_t a, int16_t b, uint32_t t0, int32_t dur, int16_t rng) {
  if (rng >= 8) {
    rng/=2; dur/=2; int16_t mid=(a+b-rng)/2+random(rng); uint32_t tm=t0+dur;
    split(a, mid, t0, dur, rng); split(mid, b, tm, dur, rng);
  } else {
    int32_t dt; int16_t v; while ((dt = (micros() - t0)) < dur) {
      v = a + (((b - a) * dt) / dur); v = constrain(v, IRIS_MIN, IRIS_MAX); frame(v);
    }
  }
}
#endif

// -------------------- loop -----------------------------------------------
void loop() {
#if defined(LIGHT_PIN) && (LIGHT_PIN >= 0)
  int16_t v = analogRead(LIGHT_PIN);
  #ifdef LIGHT_PIN_FLIP
    v = 1023 - v;
  #endif
  v = constrain(v, LIGHT_MIN, LIGHT_MAX) - LIGHT_MIN;
  #ifdef LIGHT_CURVE
    v = (int16_t)(pow((double)v / (double)(LIGHT_MAX - LIGHT_MIN), LIGHT_CURVE) * (double)(LIGHT_MAX - LIGHT_MIN));
  #endif
  v = map(v, 0, (LIGHT_MAX - LIGHT_MIN), IRIS_MAX, IRIS_MIN);
  #ifdef IRIS_SMOOTH
    static int16_t irisValue = (IRIS_MIN + IRIS_MAX) / 2;
    irisValue = ((irisValue * 15) + v) / 16;
    frame(irisValue);
  #else
    frame(v);
  #endif
#else
  newIris = random(IRIS_MIN, IRIS_MAX);
  split(oldIris, newIris, micros(), 10000000L, IRIS_MAX - IRIS_MIN);
  oldIris = newIris;
#endif
}
