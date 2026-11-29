// Uncanny Eyes configuration -- eye style, pins, blink, pupil, inputs.
// Motion (IMU / no IMU), eye zoom and mirroring are at the top of the .ino.

// GRAPHICS SETTINGS (appearance of eye) -----------------------------------

// Symmetrical eyelids give a simpler "football-shaped" eye that's the same
// left and right. Comment out for distinct left/right eyes (tear-duct corner).
#define SYMMETRICAL_EYELID

// EYE STYLE -- enable ONE. Every eye works on the 240x240 screens:
//  - 240 eyes are full resolution (sharpest).
//  - 128 eyes are Adafruit's originals, scaled up to fill the screen (softer).
// Each eye file sets its own pupil range (IRIS_MIN / IRIS_MAX).

// 240x240:
#include "graphics/default_large.h"     // Human-ish hazel eye -OR-
//#include "graphics/dragonEye_240.h"   // Slit pupil fiery dragon/demon eye -OR-
//#include "graphics/catEye_240.h"      // Cartoonish cat (flat "2D" colors) -OR-

// 128x128 (scaled up):
//#include "graphics/defaultEye.h"      // Standard human-ish hazel eye -OR-
//#include "graphics/dragonEye.h"       // Slit pupil fiery dragon/demon eye -OR-
//#include "graphics/noScleraEye.h"     // Large iris, no sclera -OR-
//#include "graphics/goatEye.h"         // Horizontal pupil goat/Krampus eye -OR-
//#include "graphics/newtEye.h"         // Eye of newt -OR-
//#include "graphics/terminatorEye.h"   // Git to da choppah! -OR-
//#include "graphics/catEye.h"          // Cartoonish cat (flat "2D" colors) -OR-
//#include "graphics/owlEye.h"          // Minerva the owl (DISABLE TRACKING) -OR-
//#include "graphics/naugaEye.h"        // Nauga googly eye (DISABLE TRACKING) -OR-
//#include "graphics/doeEye.h"          // Cartoon deer eye (DISABLE TRACKING)

// DISPLAY HARDWARE SETTINGS (connections) ---------------------------------
// The screen TYPE is picked at the top of the .ino.

// ---- Only for GC9B72 (360x360) screens -- ignored for GC9A01A ----
// Tip: use a 240 eye above on these screens; 128 eyes look blocky at 360.

// SPI clock. Drop to 30000000 or 20000000 if you get speckles or a garbled
// image (long jumpers / breadboard). Higher = more frames per second.
#define GC9B72_SPI_FREQ 40000000

// Send both eyes at the same time with DMA (each eye on its own SPI bus).
// Comment out for plain blocking SPI (about half the frame rate).
#define USE_SPI_DMA

// Lines per drawing strip. 20 -> 18 strips per frame, ~57 KB RAM total.
// Should divide 360 evenly (12, 18, 20, 24, 30, 36, 40, 45).
#define STRIP_LINES 20

//#define INVERT_COLORS     // uncomment if colors come out as a photo negative
//#define COLOR_ORDER_BGR   // uncomment if red and blue are swapped

// Backlight: the GC9B72 module's BL pad must be HIGH or the screen stays
// black. Either tie BL to 3.3V, or put both BL pads on a pin here.
//#define DISPLAY_BACKLIGHT  4

// ---- Pins (both screen types) ----
// One line per eye: pins for that eye's screen, a wink button pin (-1 if
// none), screen rotation (0-3) and an init option (unused).
// Each eye is on its own SPI bus (required for GC9B72).

eyeInfo_t eyeInfo[] = {
  //CS  DC MOSI SCK RST WINK ROT INIT
#if defined(__MK64FX512__) || defined(__MK66FX1M0__)   // Teensy 3.5 / 3.6
   {29,31,  21, 32,  28, -1,  0, 0 }, // RIGHT EYE
   {10, 9,  11, 13,  8, -1,  0, 0 }, // LEFT EYE
#else                                                  // Teensy 4.1
   {0,  2,  26, 27,  3, -1,  0, 0 }, // RIGHT EYE
   {10, 9,  11, 13,  8, -1,  0, 0 }, // LEFT EYE
#endif
};

// INPUT SETTINGS (for controlling eye motion) -----------------------------

// JOYSTICK: analog X/Y inputs to steer the eyes by hand. Used when USE_IMU
// is off (or no IMU is found). Leave commented for eyes that move on their own.
//#define JOYSTICK_X_PIN A0 // Analog pin for eye horiz pos
//#define JOYSTICK_Y_PIN A1 // Analog pin for eye vert position
//#define JOYSTICK_X_FLIP   // If defined, reverse stick X axis
//#define JOYSTICK_Y_FLIP   // If defined, reverse stick Y axis

#define TRACKING            // If defined, eyelid tracks pupil (turn off for owl/nauga/doe)
#define AUTOBLINK           // If defined, eyes also blink on their own

// BLINK BUTTON: button to GND that blinks both eyes. Don't use pin 7 if the
// IMU recenter button (RECENTER_PIN in the .ino) is on 7.
//#define BLINK_PIN         1

// LIGHT SENSOR: photocell (or potentiometer) to control pupil size.
// If not defined, the pupils change size on their own.
//#define LIGHT_PIN      A3 // Photocell or potentiometer
//#define LIGHT_PIN_FLIP    // If defined, reverse reading from dial/photocell
#define LIGHT_MIN       0   // Lower reading from sensor
#define LIGHT_MAX    1023   // Upper reading from sensor

#define IRIS_SMOOTH         // If enabled, filter input from LIGHT_PIN
#if !defined(IRIS_MIN)      // Each eye file may set its own MIN/MAX
  #define IRIS_MIN      120 // Iris size (0-1023) in brightest light
#endif
#if !defined(IRIS_MAX)
  #define IRIS_MAX      900 // Iris size (0-1023) in darkest light
#endif
