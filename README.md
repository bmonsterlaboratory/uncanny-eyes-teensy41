# Uncanny Eyes for Teensy 4.1 + dual round displays

Animated "uncanny eyes" on two round TFTs, driven by a Teensy 4.1. Works with **GC9A01A 1.28" 240x240** or **GC9B72 360x360** screens.
An optional MPU6050 (GY-521) IMU steers the gaze, so the eyes look the way you tilt them. No IMU? The eyes wander on their own, or follow a joystick.

Part of the **Bmonster Laboratory** builds.

![240x240 eyes](docs/eyes-240.png)

## Step 1: which screens do you have?

Open the sketch and set the very first setting to match your screens. Everything else works the same on both.

```cpp
#define SCREEN_GC9A01A       // 1.28" round, 240x240
// #define SCREEN_GC9B72     // round, 360x360 (extra settings in config.h)
```

| | GC9A01A | GC9B72 |
|---|---|---|
| Resolution | 240x240 | 360x360 |
| Wiring | Same pins (table below) | Same pins (table below) |
| Extra libraries | `GC9A01A_t3n`, `Adafruit_GFX` | none (driver is included) |
| Best eyes | 240 eyes (128 eyes are fine) | 240 eyes (128 eyes look blocky) |
| Frame rate | Faster | Slower (bigger screens). About 19 fps at the default SPI speed |

## Features

- **With or without a gyro.** One sketch for both. If `USE_IMU` is on but no MPU6050 is plugged in, the eyes move on their own instead of freezing.
- **Two screen types.** 1.28" GC9A01A (240x240) or the bigger GC9B72 (360x360). Pick one setting. (GC9B72 support contributed by Jamie Hall.)
- **Any eye works on either screen.** Sharp 240x240 eyes, or any of Adafruit's 128x128 originals scaled up to fill the screen.
- **Eye zoom.** Make the eye smaller or bigger on the screen with one number.
- **Recenter button** (IMU): press to make the current tilt "straight ahead".
- **Light squint.** Shine a flashlight at a photoresistor and the eyes squint, hold it for a few seconds after the light's gone, then open back up.
- Joystick, light sensor (pupils react to light), blink and wink buttons, auto-blink, eyelids that follow the pupil.

## Hardware

| Part | Notes |
|---|---|
| Teensy 4.1 | Main board |
| 2x round TFT: GC9A01A 1.28" (240x240) **or** GC9B72 (360x360) | One per eye, each on its own SPI bus |
| MPU6050 / GY-521 (optional) | I2C (Wire), steers the eyes |
| Push button (optional) | Recenter the IMU gaze |
| Photoresistor + 10K resistor (optional) | Light squint |

### Wiring (Teensy 4.1)

| Signal | Right eye | Left eye |
|---|---|---|
| CS   | 0  | 10 |
| DC   | 2  | 9  |
| MOSI | 26 | 11 |
| SCK  | 27 | 13 |
| RST  | 3  | 8  |
| VCC / GND | 3.3V / GND | 3.3V / GND |

- MPU6050: SDA -> 18, SCL -> 19, VCC -> 3.3V, GND -> GND.
- Recenter button: pin 7 -> button -> GND.
- Photoresistor (light squint): 3.3V -> photoresistor -> A0 (pin 14), and a 10K resistor from A0 -> GND.
- Joystick (optional): X -> A0, Y -> A1. If you also use the light squint, move the joystick or `SQUINT_PIN` to a different pin. The sketch won't compile with both on the same pin, so it tells you.

Display pins are set in `eyeInfo[]` in `config.h`.

Both screen types use the same pins. Each eye has to be on its own SPI bus (right eye on SPI1 = pins 26/27, left eye on SPI = 11/13), which is what this table does.

**Grounds:** every GND pin on the Teensy is the same ground, so it doesn't matter which one you use. Just make sure every screen, the IMU and the photoresistor all connect back to a Teensy GND. Short, solid ground wires help at high SPI speeds.

**GC9B72 backlight:** the module's BL pad must be HIGH or the screen stays black. Tie BL to 3.3V, or wire it to a pin and set `DISPLAY_BACKLIGHT` in `config.h`.

## Software

1. Arduino IDE with **Teensyduino** installed.
2. Libraries:
   - `GC9A01A_t3n` (KurtE's Teensy GC9A01A driver): GC9A01A screens only
   - `Adafruit_GFX`: GC9A01A screens only
   - `MPU6050_tockn`: only needed with `USE_IMU` on
   - GC9B72 screens need no display library. The driver (`GC9B72_t4.h`) is in the sketch folder.
3. Open `uncannyEyes_GC9A01A/uncannyEyes_GC9A01A.ino`.
4. **Tools -> Board -> Teensy 4.1**, then **Tools -> Optimize -> Fastest**.
5. Upload.

The folder and the `.ino` must keep the same name (`uncannyEyes_GC9A01A`) or the Arduino IDE won't open it. (The name is from the original 240 version; the same sketch runs both screen types.)

Open the Serial Monitor at 115200 to see whether the IMU was found and the frame rate.

## Settings

### Top of `uncannyEyes_GC9A01A.ino`

| Setting | What it does |
|---|---|
| `SCREEN_GC9A01A` / `SCREEN_GC9B72` | Which screens you have. Turn on exactly one. |
| `USE_IMU` | On: the MPU6050 steers the eyes (falls back to wandering if none is found). Comment it out for a no-gyro build. Then the `MPU6050_tockn` library isn't needed. |
| `EYE_ZOOM` | Eye size on screen, in percent. `100` fills the screen, `70` is smaller with a black border, `125` zooms in. |
| `MIRROR_EYES` | Makes the two eyes left/right mirror images (inner corners face each other). Comment out to show the same image on both. |
| `USE_ASYNC_UPDATES` | GC9A01A only. Faster frame rate. Leave on. |
| `RECENTER_PIN` | IMU only. Button on this pin (to GND) makes the current tilt "straight ahead". Default pin 7. |
| `IMU_RECENTER_AT_START` | IMU only. Whatever angle it's at on power-up becomes straight ahead. Good if the IMU is mounted crooked. |
| `FULL_SCALE_DEG` | Tilt needed for full eye travel. Smaller = more responsive. |
| `OUT_SMOOTH` | Higher = snappier eye movement. |
| `MOUNT_YAW_QUADRANT` | Rotate the IMU axes (0, 1, 2, 3 = 0, 90 CCW, 180, 90 CW) to match how the board is mounted. |
| `ROLL_SIGN` / `PITCH_SIGN` | Set to `-1` to flip an axis. |

#### Light squint

![Light squint](docs/squint.png)

Turn on `USE_SQUINT` once a photoresistor is wired (with nothing connected the pin floats and the eyes would squint at random).

| Setting | What it does |
|---|---|
| `USE_SQUINT` | Turns the light squint on. |
| `SQUINT_PIN` | Photoresistor pin. Default `A0` (pin 14). |
| `SQUINT_PIN_FLIP` | Turn on if the reading goes *down* when you shine a light (photoresistor and resistor swapped). |
| `SQUINT_LIGHT_START` | Light reading where squinting starts. Default 375. |
| `SQUINT_LIGHT_FULL` | Reading for a full squint. Default 600. |
| `SQUINT_MIN_OPEN` | How open the eye stays at full squint, in percent. Lower = tighter squint. |
| `SQUINT_CLOSE_SPEED` / `SQUINT_OPEN_SPEED` | Smaller = faster squint / faster opening. |
| `SQUINT_HOLD_MS` | Keeps squinting this long after the light goes away. Default 3000 (3 s). |
| `SQUINT_STYLE` | `0` = straight top and bottom edges. `1` = eyelids come down (heavy-lidded look). |
| `SQUINT_DEBUG` | Prints the light reading once a second in the Serial Monitor. Use it to set the start/full numbers for your room and flashlight. |

While squinting, the eyes stop looking up or down and stay level. Set `LIGHT_PIN` in `config.h` to the same pin if you also want the pupils to shrink in bright light.

### `config.h`

| Setting | What it does |
|---|---|
| Eye style | Which eye to show (see below). |
| `SYMMETRICAL_EYELID` | Simple football-shaped eyelids. Comment out for distinct left/right eyes. |
| `JOYSTICK_X_PIN` / `JOYSTICK_Y_PIN` | Steer the eyes by hand (used when there's no IMU). |
| `TRACKING` | Upper eyelid follows the pupil. Turn off for owl, nauga and doe. |
| `AUTOBLINK` | Eyes blink on their own. |
| `BLINK_PIN` | Button that blinks both eyes. Don't put it on pin 7 if you use the recenter button. |
| `LIGHT_PIN` | Photocell or pot to control pupil size. Without it, the pupils change on their own. |

**GC9B72 screens only** (ignored for GC9A01A):

| Setting | What it does |
|---|---|
| `GC9B72_SPI_FREQ` | SPI speed, default 40 MHz. Higher = more frames per second. Drop to 30 or 20 MHz if you see speckles or a garbled picture. |
| `USE_SPI_DMA` | Sends both eyes at the same time. Leave on (about twice the frame rate). |
| `STRIP_LINES` | How many rows are drawn at a time. Default 20 is fine. |
| `INVERT_COLORS` | Turn on if the picture looks like a photo negative. |
| `COLOR_ORDER_BGR` | Turn on if red and blue are swapped. |
| `DISPLAY_BACKLIGHT` | Pin wired to the BL pads, if BL isn't tied to 3.3V. |

## Changing eyes

The `graphics` folder holds the eye designs. Each file is a full set of image tables (white of the eye, iris, eyelid shapes, pupil map). The sketch uses one at a time, and **every one of them works** on both screen types:

| File | Size | Eye |
|---|---|---|
| `default_large.h` | 240 | Human hazel eye (default) |
| `dragonEye_240.h` | 240 | Fiery dragon/demon eye with a slit pupil |
| `catEye_240.h` | 240 | Cartoon cat, flat yellow with a slit pupil |
| `defaultEye.h` | 128 | Human hazel eye |
| `dragonEye.h` | 128 | Dragon |
| `noScleraEye.h` | 128 | Big iris, no white |
| `goatEye.h` | 128 | Goat / Krampus, horizontal pupil |
| `newtEye.h` | 128 | Newt |
| `terminatorEye.h` | 128 | Terminator |
| `catEye.h` | 128 | Cartoon cat |
| `owlEye.h` | 128 | Owl (turn off `TRACKING`) |
| `naugaEye.h` | 128 | Nauga googly eye (turn off `TRACKING`) |
| `doeEye.h` | 128 | Cartoon deer (turn off `TRACKING`) |

240 eyes are full resolution on GC9A01A screens. 128 eyes are scaled up automatically to fill the screen, so they look a bit softer. On the 360x360 GC9B72 screens every eye is scaled up, so **use the 240 eyes there**. The 128 ones get blown up almost 3x and look blocky.

To switch, open `config.h`, put `//` in front of the eye that's on now, and remove `//` from the one you want. Only one can be on at a time. Then upload again.

```cpp
//#include "graphics/default_large.h"   // Human-ish hazel eye -OR-
#include "graphics/dragonEye_240.h"     // Slit pupil fiery dragon/demon eye -OR-
//#include "graphics/catEye_240.h"      // Cartoonish cat (flat "2D" colors) -OR-
```

Each eye file sets its own pupil range (`IRIS_MIN` / `IRIS_MAX`), so you don't have to change anything else.

### Making more sharp 240x240 eyes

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

5. Add a line for it in the eye list in `config.h`.

The owl's source images aren't in Adafruit's repo, so it can't be rebuilt at 240 this way (the 128 version still works, scaled up).

## Troubleshooting

- **Serial Monitor says "no MPU6050 found"**: check SDA/SCL (18/19), 3.3V and GND. The eyes keep running on their own meanwhile.
- **Eyes move the wrong way when tilted**: change `MOUNT_YAW_QUADRANT` first, then `ROLL_SIGN` / `PITCH_SIGN`.
- **Eyes don't look straight ahead at rest**: press the recenter button, or turn on `IMU_RECENTER_AT_START`.
- **One eye is mirrored wrong or the eyes look in opposite directions**: try turning `MIRROR_EYES` off.
- **Eyes squint at random / never squint**: check the photoresistor wiring and watch the `SQUINT light=` readings in the Serial Monitor. Set `SQUINT_LIGHT_START` a bit above your normal room reading. A reading stuck at 0 means it's not connected.
- **GC9B72 screen stays black**: the BL (backlight) pad has to be HIGH. Tie it to 3.3V, or set `DISPLAY_BACKLIGHT`.
- **GC9B72 colors look like a negative / red and blue swapped**: turn on `INVERT_COLORS` / `COLOR_ORDER_BGR` in `config.h`.
- **GC9B72 speckles or garbled picture**: lower `GC9B72_SPI_FREQ`, shorten the wires, and give each screen its own ground wire.
- **Serial Monitor says "is not a hardware SPI pair"**: that screen's MOSI/SCK pins aren't an SPI port. Use the pins in the wiring table.
- **Arduino IDE won't open the sketch**: the folder name must match the `.ino` name.

## Files

```
uncannyEyes_GC9A01A/
  uncannyEyes_GC9A01A.ino        main sketch + options
  config.h                       eye style, pins, blink/pupil/joystick/light settings
  imu_mpu6050_tockn_teensy41.h   MPU6050 gaze driver
  GC9B72_t4.h                    GC9B72 360x360 screen driver (only used with SCREEN_GC9B72)
  graphics/                      eye image tables (one eye used at a time)
tools/
  eyegen.py                      makes 240x240 eye files from Adafruit's source images
docs/
  eyes-240.png                   preview of the 240 eyes
  squint.png                     light squint, step by step
```

## Credits

Based on Adafruit's **Uncanny Eyes** by Phil Burgess (Adafruit Industries, MIT license), and the eye graphics that come with it.
Display driver by KurtE (`GC9A01A_t3n`).
GC9B72 360x360 support (driver and strip/DMA drawing) contributed by Jamie Hall. The GC9B72 init sequence is from xboot's `fb-gc9b72.c` (MIT).
IMU gaze control, light squint, eye scaling/zoom and the Teensy 4.1 dual-screen build by Bmonster Laboratory.
