# Uncanny Eyes for Teensy 4.1 + dual GC9A01A round displays

Animated "uncanny eyes" on two 1.28" 240x240 GC9A01A round TFTs, driven by a Teensy 4.1.
An MPU6050 (GY-521) IMU steers the gaze, so the eyes look the way you tilt them.

Part of the **Bmonster Laboratory** builds.

## Hardware

| Part | Notes |
|---|---|
| Teensy 4.1 | Main board |
| 2x GC9A01A 1.28" round TFT (240x240) | One per eye, on separate SPI buses |
| MPU6050 / GY-521 | I2C (Wire), steers the eyes |

### Wiring (Teensy 4.1)

| Signal | Right eye | Left eye |
|---|---|---|
| CS   | 0  | 10 |
| DC   | 2  | 9  |
| MOSI | 26 | 11 |
| SCK  | 27 | 13 |
| RST  | 3  | 8  |
| VCC / GND | 3.3V / GND | 3.3V / GND |

MPU6050: SDA -> 18, SCL -> 19, VCC -> 3.3V, GND -> GND.

Pins are set in `eyeInfo[]` in `config.h`.

## Software

1. Arduino IDE with **Teensyduino** installed.
2. Libraries:
   - `GC9A01A_t3n` (KurtE's Teensy GC9A01A driver)
   - `Adafruit_GFX`
   - `MPU6050_tockn`
3. Open `uncannyEyes_GC9A01A/uncannyEyes_GC9A01A.ino`.
4. **Tools -> Board -> Teensy 4.1**, then **Tools -> Optimize -> Fastest**.
5. Upload.

The folder and the `.ino` must keep the same name (`uncannyEyes_GC9A01A`) or the Arduino IDE won't open it.

## Settings

Options at the top of `uncannyEyes_GC9A01A.ino`:

- `USE_IMU`: comment out to let the eyes wander on their own.
- `FULL_SCALE_DEG`: tilt needed for full eye travel. Smaller = more responsive.
- `OUT_SMOOTH`: higher = snappier eye movement.
- `MOUNT_YAW_QUADRANT`: rotate the IMU axes (0, 1, 2, 3 = 0, 90 CCW, 180, 90 CW) to match how the board is mounted.
- `ROLL_SIGN` / `PITCH_SIGN`: set to `-1` to flip an axis.

In `config.h`:

- `AUTOBLINK`, `TRACKING` (eyelids follow the pupil), and the `IRIS_MIN` / `IRIS_MAX` pupil range.

## Changing eyes

![240x240 eyes](docs/eyes-240.png)

The `graphics` folder holds the eye designs. Each file is a full set of image tables (white of the eye, iris, eyelid shapes, pupil map). The sketch uses one at a time.

**Eyes made for these 240x240 screens:**

| File | Eye |
|---|---|
| `default_large.h` | Human hazel eye (default) |
| `dragonEye_240.h` | Fiery dragon/demon eye with a slit pupil |
| `catEye_240.h` | Cartoon cat, flat yellow with a slit pupil |

To switch, open `config.h`, find the `DISPLAY_SIZE == 240` block, put `//` in front of the eye that's on now, and remove `//` from the one you want. Only one can be on at a time. Then upload again.

```cpp
#if( DISPLAY_SIZE == 240 )
//#include "graphics/default_large.h"   // Human-ish hazel eye -OR-
#include "graphics/dragonEye_240.h"     // Slit pupil fiery dragon/demon eye -OR-
//#include "graphics/catEye_240.h"      // Cartoonish cat (flat "2D" colors)
```

Each eye file sets its own `IRIS_MIN` / `IRIS_MAX`, so the pupil range adjusts by itself.

**The other files** (`defaultEye.h`, `goatEye.h`, `newtEye.h`, `noScleraEye.h`, `terminatorEye.h`, `owlEye.h`, `naugaEye.h`, `doeEye.h`) are Adafruit's original **128x128** eyes. They will **not** draw correctly with `DISPLAY_SIZE 240`. To use one, make a 240 version first (below).

### Making more 240x240 eyes

`tools/eyegen.py` builds a 240 version of any Adafruit eye from its source images. It does the same job as Adafruit's `tablegen.py`, but scales everything from 128 to 240 (1.875x).

1. Download Adafruit's source images: https://github.com/adafruit/Uncanny_Eyes (folder `convert/<eyeName>`).
2. Install Python and Pillow: `pip install pillow`
3. Work out the pupil range. Take `IRIS_MIN` / `IRIS_MAX` from the top of the 128 file (if it doesn't set them, use the sketch defaults, 120 / 900), and convert each one:
   `new = 1023 - (1023 - old) * 128 / 240`, rounded.
   Example: `newtEye.h` uses 180 / 750, so the 240 version uses **573 / 877**. Defaults 120 / 900 become **541 / 957**.

4. Run it (newt as the example):

   ```
   python tools/eyegen.py Uncanny_Eyes/convert/newtEye 240 573 877 NEWT_EYE_240_H 80 > uncannyEyes_GC9A01A/graphics/newtEye_240.h
   ```

   The last number (`80`) is the iris diameter, copied from `IRIS_WIDTH` in the 128 file. Eyes that come with a `pupilMap.png` (dragon, goat, cat) don't need it.

5. Add a line for it in the `DISPLAY_SIZE == 240` block of `config.h`.

Notes:
- Owl, nauga and doe were designed with eyelid tracking off. Comment out `#define TRACKING` in `config.h` for those.
- The owl's source images aren't in Adafruit's repo, so it can't be rebuilt at 240 this way.

## Files

```
uncannyEyes_GC9A01A/
  uncannyEyes_GC9A01A.ino        main sketch
  config.h                       pins, eye style, blink/iris options
  imu_mpu6050_tockn_teensy41.h   MPU6050 gaze driver
  graphics/                      eye image tables (one eye used at a time)
tools/
  eyegen.py                      makes 240x240 eye files from Adafruit's source images
docs/
  eyes-240.png                   preview of the 240 eyes
```

## Credits

Based on Adafruit's **Uncanny Eyes** by Phil Burgess (Adafruit Industries), and the eye graphics that come with it.
Display driver by KurtE (`GC9A01A_t3n`). IMU gaze control and Teensy 4.1 / dual GC9A01A port by Bmonster Laboratory.
