//--------------------------------------------------------------------------
// Uncanny Eyes -- Teensy 4.1 + two round TFT displays
// Bmonster Laboratory build: GC9A01A (240x240) or GC9B72 (360x360) screens,
// MPU6050 gaze control, light squint, any-size eye artwork, eye zoom.
//
// Based on Adafruit's Uncanny Eyes, written by Phil Burgess / Paint Your
// Dragon for Adafruit Industries (MIT license). Please support Adafruit and
// open-source hardware by purchasing products from Adafruit!
// GC9B72 360x360 support (driver + strip/DMA drawing) contributed by
// Jamie Hall.
//
// Settings are at the top of this file and in config.h (eye style, pins,
// blink, pupil, joystick, light sensor).
//--------------------------------------------------------------------------

// ======================= WHICH SCREENS DO YOU HAVE? ======================
// Pick ONE. Everything else works the same on both.
#define SCREEN_GC9A01A       // 1.28" round, 240x240
// #define SCREEN_GC9B72     // round, 360x360 (extra settings in config.h)

// ======================= PROJECT OPTIONS =================================

// EYE MOTION -- what steers the eyes:
//   USE_IMU defined    -> the MPU6050 (GY-521) steers the gaze. If no IMU is
//                         found at power-up, the eyes wander on their own.
//   USE_IMU commented  -> no gyro needed (or installed). Eyes wander on their
//                         own, or follow a joystick if JOYSTICK_X_PIN and
//                         JOYSTICK_Y_PIN are set in config.h.
#define USE_IMU

// EYE SIZE ON SCREEN, in percent. 100 = the eye fills the screen.
// Lower shrinks it (black border around it), higher zooms in.
#define EYE_ZOOM 100

// Mirror the two eyes so they're left/right images of each other
// (the inner corners face each other, like real eyes).
#define MIRROR_EYES

// GC9A01A only: faster frame rate (send one eye to its screen while drawing
// the other). GC9B72 screens always send both eyes at once.
#define USE_ASYNC_UPDATES

// ---- Light squint (photoresistor) ----
// Shine a light at a photoresistor and the eyes squint, hold a moment, then
// open back up. Wiring: photoresistor from 3.3V to SQUINT_PIN, and a 10K
// resistor from SQUINT_PIN to GND (more light = higher reading).
// Leave USE_SQUINT off if no photoresistor is connected -- a floating pin
// gives random readings.
// #define USE_SQUINT
#define SQUINT_PIN          A0    // Teensy 4.1 pin 14
// #define SQUINT_PIN_FLIP        // use if the reading goes DOWN when you shine a light
#define SQUINT_LIGHT_START  375   // reading where squinting starts
#define SQUINT_LIGHT_FULL   600   // reading for a full squint
#define SQUINT_MIN_OPEN     25    // how open the eye stays at full squint, in percent (lower = tighter squint)
#define SQUINT_CLOSE_SPEED  8     // smaller = squints faster
#define SQUINT_OPEN_SPEED   7     // smaller = opens back up faster
#define SQUINT_HOLD_MS      3000  // keep squinting this long after the light goes away
#define SQUINT_STYLE        0     // 0 = straight top/bottom edges, 1 = eyelids come down (heavy-lidded)
#define SQUINT_DEBUG              // print light readings once a second (for setting the numbers above)

// ---- IMU options (only used with USE_IMU) ----

// Recenter button: press to make the current tilt "looking straight ahead".
// Wire a button from this pin to GND. Harmless if nothing is connected.
#define RECENTER_PIN 7

// Make whatever angle the IMU is at power-up the straight-ahead position
// (handy if the IMU is mounted at an angle). Keep it still while it starts.
// #define IMU_RECENTER_AT_START

// IMU tuning
#define FULL_SCALE_DEG       22.0f   // tilt for full eye travel; smaller = more responsive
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

// =========================================================================

#if defined(SCREEN_GC9A01A) && defined(SCREEN_GC9B72)
#error "Pick only ONE screen type at the top of the sketch"
#endif
#if !defined(SCREEN_GC9A01A) && !defined(SCREEN_GC9B72)
#error "Pick a screen type at the top of the sketch (SCREEN_GC9A01A or SCREEN_GC9B72)"
#endif

#include <SPI.h>
#include <math.h>
#ifdef SCREEN_GC9A01A
#include <Adafruit_GFX.h>
#include <GC9A01A_t3n.h>
#endif

#ifdef USE_IMU
#include <Wire.h>
#include "imu_mpu6050_tockn_teensy41.h"   // needs the MPU6050_tockn library
#endif

// ------------ Display & config scaffold ------------
typedef struct {
  int8_t  cs, dc, mosi, sck, rst, wink;
  uint8_t rotation, init_option;
} eyeInfo_t;

#include "config.h"        // eye style, pins, blink/pupil settings

#ifdef SCREEN_GC9A01A
typedef GC9A01A_t3n displayType;
#define DISPLAY_SIZE 240   // physical screen size (GC9A01A round TFT)
#else
#include "GC9B72_t4.h"     // GC9B72 driver (strip + DMA, no framebuffer)
typedef GC9B72_t4 displayType;
#define DISPLAY_SIZE 360   // physical screen size (GC9B72 round TFT)
#endif

// The eye artwork can be any size: SCREEN_WIDTH comes from the eye file
// (128 for Adafruit's originals, 240 for the *_240 / large files). It's
// scaled to the physical screen when drawing.
#define ART_SIZE SCREEN_WIDTH
#if (ART_SIZE > 254)
#error "Eye artwork larger than 254 pixels isn't supported"
#endif

// Blink state
#define NOBLINK 0
#define ENBLINK 1
#define DEBLINK 2
typedef struct { uint8_t state; uint32_t duration, startTime; } eyeBlink;

#define NUM_EYES (sizeof eyeInfo / sizeof eyeInfo[0])
struct { displayType *display; eyeBlink blink; } eye[NUM_EYES];

// What frame() hands to the drawing code for one eye
typedef struct {
  uint16_t scleraX, scleraY;   // gaze, as an offset into the sclera artwork
  uint8_t  uT, lT;             // upper / lower eyelid thresholds
} eyeRender_t;

uint32_t startTime;

// Screen pixel -> artwork pixel lookup (same for X and Y). OFF_ART marks
// screen pixels outside the eye when EYE_ZOOM is under 100.
#define OFF_ART 0xFF
static uint8_t artLUT[DISPLAY_SIZE];

void buildScaleLUT() {
  const float scale = (float)ART_SIZE / (float)DISPLAY_SIZE * 100.0f / (float)EYE_ZOOM;
  for (int i = 0; i < DISPLAY_SIZE; i++) {
    int v = (int)floorf(ART_SIZE / 2.0f + (i + 0.5f - DISPLAY_SIZE / 2.0f) * scale);
    artLUT[i] = (v < 0 || v >= ART_SIZE) ? OFF_ART : (uint8_t)v;
  }
}

// -------------------- light squint ---------------------------------------
// (LIGHT_PIN in config.h can use the same photoresistor: pupils shrink AND eyes squint.)
#ifdef USE_SQUINT
static float squintLevel = 0.0f;   // 0.0 = eyes normal, 1.0 = full squint

#if defined(JOYSTICK_X_PIN) && defined(JOYSTICK_Y_PIN)
static_assert(JOYSTICK_X_PIN != SQUINT_PIN && JOYSTICK_Y_PIN != SQUINT_PIN,
              "SQUINT_PIN is the same pin as the joystick -- move one of them");
#endif

void updateSquint() {
  static uint32_t lastLightTime = 0;   // last time bright light was seen
  int light = analogRead(SQUINT_PIN);
#ifdef SQUINT_PIN_FLIP
  light = 1023 - light;
#endif
  const uint32_t now = millis();
  float target;

  if (light > SQUINT_LIGHT_START) {
    lastLightTime = now;
    target = (light >= SQUINT_LIGHT_FULL) ? 1.0f :
             (float)(light - SQUINT_LIGHT_START) / (float)(SQUINT_LIGHT_FULL - SQUINT_LIGHT_START);
  } else if (now - lastLightTime < SQUINT_HOLD_MS) {
    target = squintLevel;              // light's gone, hold the squint a moment
  } else {
    target = 0.0f;                     // open back up
  }

  const float speed = (target > squintLevel) ? SQUINT_CLOSE_SPEED : SQUINT_OPEN_SPEED;
  squintLevel += (target - squintLevel) / speed;
  if (squintLevel < 0.01f) squintLevel = 0.0f;
  if (squintLevel > 0.99f) squintLevel = 1.0f;

#ifdef SQUINT_DEBUG
  static uint32_t lastDebug = 0;
  if (now - lastDebug > 1000) {
    Serial.printf("SQUINT light=%d target=%.2f squint=%.2f%s\n", light, target, squintLevel,
                  light == 0 ? "  (reading 0: check photoresistor wiring)" : "");
    lastDebug = now;
  }
#endif
}

#if (SQUINT_STYLE == 0)
// Squint style 0: only a band across the middle of the eye stays visible
static inline void squintBand(uint16_t &top, uint16_t &bottom) {
  const uint16_t eyeSpan  = (EYE_ZOOM >= 100) ? DISPLAY_SIZE : DISPLAY_SIZE * EYE_ZOOM / 100;
  const uint16_t openRows = eyeSpan * (1.0f - squintLevel * (100 - SQUINT_MIN_OPEN) / 100.0f);
  top    = (DISPLAY_SIZE - openRows) / 2;
  bottom = top + openRows;
}
#endif
#endif // USE_SQUINT

#ifdef SCREEN_GC9B72
// Ping-pong strip buffers, two per eye (DTCM, not cached -> DMA-safe)
#define NUM_STRIPS ((DISPLAY_SIZE + STRIP_LINES - 1) / STRIP_LINES)
static uint16_t stripBuf[NUM_EYES][2][STRIP_LINES * DISPLAY_SIZE] __attribute__((aligned(32)));
#endif

// -------------------- setup ----------------------------------------------
void setup(void) {
  uint8_t e;
  Serial.begin(115200);
  while (!Serial && millis() < 2000 );
  delay(200);
  Serial.println("Init");

  randomSeed(analogRead(A3));

#ifdef USE_IMU
  initIMU();   // finds the MPU6050; if it's missing the eyes move on their own
#if defined(RECENTER_PIN) && (RECENTER_PIN >= 0)
  pinMode(RECENTER_PIN, INPUT_PULLUP);
#endif
#ifdef IMU_RECENTER_AT_START
  if (imuAvailable()) {
    uint32_t t0 = millis();
    while (millis() - t0 < 1000) { updateIMU(); delay(2); }  // let the filter settle
    recenterIMU();
    Serial.println("IMU: recentered at start");
  }
#endif
#endif

  buildScaleLUT();

#ifdef DISPLAY_BACKLIGHT
  pinMode(DISPLAY_BACKLIGHT, OUTPUT);
  digitalWrite(DISPLAY_BACKLIGHT, LOW);   // off until the screens are set up
#endif

#ifdef SCREEN_GC9A01A
  // ---- GC9A01A 240x240 ----
  for (e = 0; e < NUM_EYES; e++) {
    eye[e].display = new displayType(eyeInfo[e].cs, eyeInfo[e].dc, eyeInfo[e].rst,
                                     eyeInfo[e].mosi, eyeInfo[e].sck);
    eye[e].blink.state = NOBLINK;
    if (eyeInfo[e].cs >= 0) { pinMode(eyeInfo[e].cs, OUTPUT); digitalWrite(eyeInfo[e].cs, HIGH); }
    if (eyeInfo[e].wink >= 0) pinMode(eyeInfo[e].wink, INPUT_PULLUP);
  }

#if defined(DISPLAY_RESET) && (DISPLAY_RESET >= 0)
  pinMode(DISPLAY_RESET, OUTPUT);
  digitalWrite(DISPLAY_RESET, LOW);  delay(1);
  digitalWrite(DISPLAY_RESET, HIGH); delay(50);
#endif

  for (e = 0; e < NUM_EYES; e++) {
    eye[e].display->begin();
    eye[e].display->setRotation(eyeInfo[e].rotation);
  }

#ifdef MIRROR_EYES
  // Mirror first display in X
  const uint8_t mirrorTFT[]  = { 0x8, 0x20, 0x40, 0xE0 };
  eye[0].display->sendCommand(GC9A01A_MADCTL, &mirrorTFT[eyeInfo[0].rotation & 3], 1);
#endif

  for (e = 0; e < NUM_EYES; e++) {
    if (!eye[e].display->useFrameBuffer(1)) Serial.printf("%d: Use Frame Buffer failed\n", e);
  }

#else
  // ---- GC9B72 360x360 ----
  // Deselect every CS first so one panel can't hear another's init
  for (e = 0; e < NUM_EYES; e++) { pinMode(eyeInfo[e].cs, OUTPUT); digitalWrite(eyeInfo[e].cs, HIGH); }

#ifdef INVERT_COLORS
  const bool invert = true;
#else
  const bool invert = false;
#endif
#ifdef COLOR_ORDER_BGR
  const bool bgr = true;
#else
  const bool bgr = false;
#endif
#ifdef MIRROR_EYES
  const bool mirrorFirst = true;
#else
  const bool mirrorFirst = false;
#endif

  for (e = 0; e < NUM_EYES; e++) {
    Serial.printf("Init GC9B72 #%d (CS %d DC %d MOSI %d SCK %d RST %d)\n", e,
                  eyeInfo[e].cs, eyeInfo[e].dc, eyeInfo[e].mosi, eyeInfo[e].sck, eyeInfo[e].rst);
    eye[e].display = new displayType(eyeInfo[e].cs, eyeInfo[e].dc, eyeInfo[e].rst,
                                     eyeInfo[e].mosi, eyeInfo[e].sck);
    eye[e].blink.state = NOBLINK;
    if (!eye[e].display->begin(GC9B72_SPI_FREQ, invert)) {
      Serial.printf("  MOSI %d / SCK %d is not a hardware SPI pair!\n", eyeInfo[e].mosi, eyeInfo[e].sck);
      while (1) delay(1000);
    }
    eye[e].display->setRotation(eyeInfo[e].rotation, mirrorFirst && (e == 0), bgr);  // mirror first display in X
    eye[e].display->fillScreen(0x0000, stripBuf[e][0], STRIP_LINES);
    if (eyeInfo[e].wink >= 0) pinMode(eyeInfo[e].wink, INPUT_PULLUP);
  }
#endif

#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
  pinMode(BLINK_PIN, INPUT_PULLUP);
#endif

#ifdef DISPLAY_BACKLIGHT
  digitalWrite(DISPLAY_BACKLIGHT, HIGH);
#endif

  startTime = millis();
}

// -------------------- drawing --------------------------------------------

// Color of one artwork pixel of an eye (same math as Adafruit's original)
static inline uint16_t artPixel(uint8_t vy, uint8_t ux, int16_t sy, int16_t iy,
                                const eyeRender_t &r, int16_t irisX0,
                                uint32_t irisThreshold, uint32_t irisScale) {
  if ((lower[vy][ux] <= r.lT) || (upper[vy][ux] <= r.uT)) return 0;   // eyelid
  const int16_t sx = (int16_t)r.scleraX + ux;
  const int16_t ix = irisX0 + ux;
  if ((iy < 0) || (iy >= IRIS_HEIGHT) || (ix < 0) || (ix >= IRIS_WIDTH)) {
    return sclera[sy][sx];
  }
  uint16_t p = polar[iy][ix];
  uint32_t d = p & 0x7F;
  if (d < irisThreshold) {
    d = d * irisScale / 65536;
    uint16_t a = (IRIS_MAP_WIDTH * (p >> 7)) / 512;
    return iris[d][a];
  }
  return sclera[sy][sx];
}

// Iris size for this frame, in artwork pixels
static inline void irisParams(uint16_t iScale, uint32_t &irisThreshold, uint32_t &irisScale) {
  irisThreshold = (ART_SIZE * (1023 - iScale) + 512) / 1024;
  irisScale     = irisThreshold ? (uint32_t)IRIS_MAP_HEIGHT * 65536 / irisThreshold : 0;
}

// Is screen row y blank (outside the zoomed eye, or squinted shut)?
static inline bool blankRow(uint16_t y, uint16_t bandTop, uint16_t bandBottom) {
  return (artLUT[y] == OFF_ART) || (y < bandTop) || (y >= bandBottom);
}

#ifdef SCREEN_GC9A01A
// GC9A01A: draw one eye into its framebuffer, then send it
void drawEye(uint8_t e, uint16_t iScale, const eyeRender_t &r) {
  uint32_t irisThreshold, irisScale;
  irisParams(iScale, irisThreshold, irisScale);
  const int16_t irisX0 = (int16_t)r.scleraX - (int16_t)(SCLERA_WIDTH  - IRIS_WIDTH ) / 2;
  const int16_t irisY0 = (int16_t)r.scleraY - (int16_t)(SCLERA_HEIGHT - IRIS_HEIGHT) / 2;

  uint16_t bandTop = 0, bandBottom = DISPLAY_SIZE;
#if defined(USE_SQUINT) && (SQUINT_STYLE == 0)
  squintBand(bandTop, bandBottom);
#endif

  for (uint16_t y = 0; y < DISPLAY_SIZE; y++) {
    if (blankRow(y, bandTop, bandBottom)) {
      for (uint16_t x = 0; x < DISPLAY_SIZE; x++) eye[e].display->drawPixel(x, y, 0);
      continue;
    }
    const uint8_t vy = artLUT[y];
    const int16_t sy = (int16_t)r.scleraY + vy;
    const int16_t iy = irisY0 + vy;
    for (uint16_t x = 0; x < DISPLAY_SIZE; x++) {
      const uint8_t ux = artLUT[x];
      const uint16_t p = (ux == OFF_ART) ? 0 : artPixel(vy, ux, sy, iy, r, irisX0, irisThreshold, irisScale);
      eye[e].display->drawPixel(x, y, p);
    }
  }

#if defined(USE_ASYNC_UPDATES)
  if (!eye[e].display->updateScreenAsync()) Serial.printf("%d : updateScreenAsync FAILED\n", e);
#else
  eye[e].display->updateScreen();
#endif
}

#else
// GC9B72: render a horizontal strip of one eye (big-endian RGB565 for SPI)
static void renderStrip(const eyeRender_t &r, uint32_t irisThreshold, uint32_t irisScale,
                        uint16_t bandTop, uint16_t bandBottom,
                        uint16_t y0, uint16_t lines, uint16_t *buf) {
  const int16_t irisX0 = (int16_t)r.scleraX - (int16_t)(SCLERA_WIDTH  - IRIS_WIDTH ) / 2;
  const int16_t irisY0 = (int16_t)r.scleraY - (int16_t)(SCLERA_HEIGHT - IRIS_HEIGHT) / 2;

  for (uint16_t y = y0; y < y0 + lines; y++) {
    if (blankRow(y, bandTop, bandBottom)) {
      for (uint16_t x = 0; x < DISPLAY_SIZE; x++) *buf++ = 0;
      continue;
    }
    const uint8_t vy = artLUT[y];
    const int16_t sy = (int16_t)r.scleraY + vy;
    const int16_t iy = irisY0 + vy;

    uint16_t lastUx = 0xFFFF;   // artwork pixels repeat across the row when
    uint16_t lastPx = 0;        // scaled up, so reuse the last result
    for (uint16_t x = 0; x < DISPLAY_SIZE; x++) {
      const uint8_t ux = artLUT[x];
      if (ux != lastUx) {
        lastUx = ux;
        const uint16_t p = (ux == OFF_ART) ? 0 : artPixel(vy, ux, sy, iy, r, irisX0, irisThreshold, irisScale);
        lastPx = (p >> 8) | (p << 8);        // byte-swap for SPI
      }
      *buf++ = lastPx;
    }
  }
}

// GC9B72: draw every eye, interleaving strips so all SPI buses send at once
static void drawEyes(uint16_t iScale, const eyeRender_t *r) {
  uint32_t irisThreshold, irisScale;
  irisParams(iScale, irisThreshold, irisScale);

  uint16_t bandTop = 0, bandBottom = DISPLAY_SIZE;
#if defined(USE_SQUINT) && (SQUINT_STYLE == 0)
  squintBand(bandTop, bandBottom);
#endif

  for (uint8_t e = 0; e < NUM_EYES; e++) eye[e].display->beginFrame();
  for (uint16_t s = 0; s < NUM_STRIPS; s++) {
    const uint16_t y0    = s * STRIP_LINES;
    const uint16_t lines = min((uint16_t)STRIP_LINES, (uint16_t)(DISPLAY_SIZE - y0));
    for (uint8_t e = 0; e < NUM_EYES; e++) {
      uint16_t *buf = stripBuf[e][s & 1];   // the other buffer may still be sending
      renderStrip(r[e], irisThreshold, irisScale, bandTop, bandBottom, y0, lines, buf);
      eye[e].display->pushStrip(buf, (size_t)lines * DISPLAY_SIZE * 2);
    }
  }
  for (uint8_t e = 0; e < NUM_EYES; e++) eye[e].display->endFrame();
}
#endif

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

// Eyes wander on their own: quick moves to random points, random pauses.
void autonomousGaze(uint32_t t, int16_t &eyeX, int16_t &eyeY) {
  static int16_t  eyeOldX = 512, eyeOldY = 512, eyeNewX = 512, eyeNewY = 512;
  static uint32_t eyeMoveStartTime = 0L;
  static int32_t  eyeMoveDuration  = 0L;
  static boolean  eyeInMotion      = false;

  int32_t dt = t - eyeMoveStartTime;
  if (eyeInMotion) {
    if (dt >= eyeMoveDuration) {
      eyeInMotion = false; eyeMoveDuration = random(3000000);
      eyeMoveStartTime = t; eyeX = eyeOldX = eyeNewX; eyeY = eyeOldY = eyeNewY;
    } else {
      int16_t e = ease[255 * dt / eyeMoveDuration] + 1;
      eyeX = eyeOldX + (((eyeNewX - eyeOldX) * e) / 256);
      eyeY = eyeOldY + (((eyeNewY - eyeOldY) * e) / 256);
    }
  } else {
    eyeX = eyeOldX; eyeY = eyeOldY;
    if (dt > eyeMoveDuration) {
      int16_t dx, dy;
      do {
        eyeNewX = random(1024); eyeNewY = random(1024);
        dx = (eyeNewX * 2) - 1023; dy = (eyeNewY * 2) - 1023;
      } while ((dx * dx + dy * dy) > (1023 * 1023));
#ifdef SCREEN_GC9B72
      // 360 frames take longer, so moves are a touch slower so they don't look like they teleport
      eyeMoveDuration = random(90000, 180000);
#else
      eyeMoveDuration = random(72000, 144000);
#endif
      eyeMoveStartTime = t; eyeInMotion = true;
    }
  }
}

// Blink state, eyelids and gaze offset for one eye
void computeEye(uint8_t e, uint32_t t, int16_t eyeX, int16_t eyeY, eyeRender_t &r) {
  // ---- Blink / wink state for this eye ----
  if (eye[e].blink.state) {
    if ((t - eye[e].blink.startTime) >= eye[e].blink.duration) {
      bool held = false;
#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
      held = held || (digitalRead(BLINK_PIN) == LOW);
#endif
      if (eyeInfo[e].wink >= 0) held = held || (digitalRead(eyeInfo[e].wink) == LOW);
      if ((eye[e].blink.state == ENBLINK) && held) {
        // stay closed while the button is held
      } else {
        if (++eye[e].blink.state > DEBLINK) {
          eye[e].blink.state = NOBLINK;
        } else {
          eye[e].blink.duration *= 2;
          eye[e].blink.startTime = t;
        }
      }
    }
  } else {
#if defined(BLINK_PIN) && (BLINK_PIN >= 0)
    if (digitalRead(BLINK_PIN) == LOW) {
      uint32_t blinkDuration = random(36000, 72000);
      for (uint8_t i = 0; i < NUM_EYES; i++) if (eye[i].blink.state == NOBLINK) {
        eye[i].blink.state = ENBLINK; eye[i].blink.startTime = t; eye[i].blink.duration = blinkDuration;
      }
    } else
#endif
    if ((eyeInfo[e].wink >= 0) && (digitalRead(eyeInfo[e].wink) == LOW)) {
      eye[e].blink.state = ENBLINK;
      eye[e].blink.startTime = t;
      eye[e].blink.duration  = random(45000, 90000);
    }
  }

  // ---- Map gaze to artwork pixels ----
  int16_t eyeXpx = map(eyeX, 0, 1023, 0, SCLERA_WIDTH  - ART_SIZE);
  int16_t eyeYpx = map(eyeY, 0, 1023, 0, SCLERA_HEIGHT - ART_SIZE);
#ifdef MIRROR_EYES
  if (e == 1) eyeXpx = (SCLERA_WIDTH - ART_SIZE) - eyeXpx;
#endif
  if (NUM_EYES > 1) eyeXpx += 4;   // eyes very slightly crossed, like they're focused nearby
  if (eyeXpx > (SCLERA_WIDTH - ART_SIZE)) eyeXpx = (SCLERA_WIDTH - ART_SIZE);

  // ---- Eyelids: upper lid follows the pupil, then blink on top ----
  static uint16_t uThreshold = ART_SIZE; uint16_t lThreshold, n;
#ifdef TRACKING
  int16_t sampleX = SCLERA_WIDTH  / 2 - (eyeXpx / 2);
  int16_t sampleY = SCLERA_HEIGHT / 2 - (eyeYpx + IRIS_HEIGHT / 4);
  if (sampleY < 0) n = 0;
  else             n = (upper[sampleY][sampleX] + upper[sampleY][SCREEN_WIDTH - 1 - sampleX]) / 2;
  uThreshold = (uThreshold * 3 + n) / 4; lThreshold = 254 - uThreshold;
#else
  uThreshold = lThreshold = 0;
#endif

  if (eye[e].blink.state) {
    uint32_t s = (t - eye[e].blink.startTime);
    if (s >= eye[e].blink.duration) s = 255; else s = 255 * s / eye[e].blink.duration;
    s = (eye[e].blink.state == DEBLINK) ? 1 + s : 256 - s;
    n = (uThreshold * s + 254 * (257 - s)) / 256;
    lThreshold = (lThreshold * s + 254 * (257 - s)) / 256;
  } else {
    n = uThreshold;
  }

#if defined(USE_SQUINT) && (SQUINT_STYLE == 1)
  // Squint: push both eyelids partway closed
  {
    // 0.55 keeps a full squint from turning into a closed blink
    // (about 0.4 of the way closed at the default SQUINT_MIN_OPEN of 25)
    const float k = squintLevel * (100 - SQUINT_MIN_OPEN) / 100.0f * 0.55f;
    n          += (uint16_t)((254 - n) * k);
    lThreshold += (uint16_t)((254 - lThreshold) * k);
  }
#endif

  r.scleraX = eyeXpx;
  r.scleraY = eyeYpx;
  r.uT      = n;
  r.lT      = lThreshold;
}

void frame(uint16_t iScale) {
  static uint32_t frames   = 0;
  int16_t         eyeX = 512, eyeY = 512;

#ifdef SCREEN_GC9A01A
  // GC9A01A: one eye per call, alternating
  static uint8_t  eyeIndex = 0;
  if (++eyeIndex >= NUM_EYES) eyeIndex = 0;
#if defined(USE_ASYNC_UPDATES)
  elapsedMillis emWait = 0;
  while (eye[eyeIndex].display->asyncUpdateActive() && (emWait < 1000)) ;
#endif
#endif

  uint32_t t = micros();
  if (!(++frames & 255)) {
    uint32_t elapsed = (millis() - startTime) / 1000;
    if (elapsed) Serial.println(frames / elapsed);   // frames per second
  }

  // ---- Gaze: IMU, then joystick, otherwise wander on their own ----
  bool gazeSet = false;
#ifdef USE_IMU
  if (imuAvailable()) {
#if defined(RECENTER_PIN) && (RECENTER_PIN >= 0)
    if (digitalRead(RECENTER_PIN) == LOW) recenterIMU();
#endif
    updateIMU();
    eyeX = getIMUEyeX();   // 0..1023
    eyeY = getIMUEyeY();   // 0..1023
    gazeSet = true;
  }
#endif
#if defined(JOYSTICK_X_PIN) && (JOYSTICK_X_PIN >= 0) && \
    defined(JOYSTICK_Y_PIN) && (JOYSTICK_Y_PIN >= 0)
  if (!gazeSet) {
    eyeX = analogRead(JOYSTICK_X_PIN);
    eyeY = analogRead(JOYSTICK_Y_PIN);
#ifdef JOYSTICK_X_FLIP
    eyeX = 1023 - eyeX;
#endif
#ifdef JOYSTICK_Y_FLIP
    eyeY = 1023 - eyeY;
#endif
    int16_t dx = (eyeX * 2) - 1023, dy = (eyeY * 2) - 1023;   // keep inside a circle
    int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
    if (d2 > (1023L * 1023L)) {
      int32_t d = (int32_t)sqrtf((float)d2);
      eyeX = ((dx * 1023L / d) + 1023) / 2;
      eyeY = ((dy * 1023L / d) + 1023) / 2;
    }
    gazeSet = true;
  }
#endif
  if (!gazeSet) autonomousGaze(t, eyeX, eyeY);

#ifdef USE_SQUINT
  updateSquint();
  // Squinting eyes look straight ahead instead of up/down
  eyeY = 512 + (int16_t)((eyeY - 512) * (1.0f - squintLevel));
#endif

  // ---- Start a blink on both eyes now and then ----
#ifdef AUTOBLINK
  if ((t - timeOfLastBlink) >= timeToNextBlink) {
    timeOfLastBlink = t;
    uint32_t blinkDuration = random(36000, 72000);
    for (uint8_t e = 0; e < NUM_EYES; e++) {
      if (eye[e].blink.state == NOBLINK) {
        eye[e].blink.state = ENBLINK; eye[e].blink.startTime = t; eye[e].blink.duration = blinkDuration;
      }
    }
    timeToNextBlink = blinkDuration * 3 + random(4000000);
  }
#endif

  // ---- Draw ----
#ifdef SCREEN_GC9A01A
  eyeRender_t r;
  computeEye(eyeIndex, t, eyeX, eyeY, r);
  drawEye(eyeIndex, iScale, r);
#else
  eyeRender_t r[NUM_EYES];
  for (uint8_t e = 0; e < NUM_EYES; e++) computeEye(e, t, eyeX, eyeY, r[e]);
  drawEyes(iScale, r);
#endif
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
