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

- Eye style: the 240x240 build uses `graphics/default_large.h`. The other eye files in `graphics/` are the smaller 128x128 sets.
- `AUTOBLINK`, `TRACKING` (eyelids follow the pupil), and the `IRIS_MIN` / `IRIS_MAX` pupil range.

## Files

```
uncannyEyes_GC9A01A/
  uncannyEyes_GC9A01A.ino        main sketch
  config.h                       pins, eye style, blink/iris options
  imu_mpu6050_tockn_teensy41.h   MPU6050 gaze driver
  graphics/                      eye image tables
```

## Credits

Based on Adafruit's **Uncanny Eyes** by Phil Burgess (Adafruit Industries), and the eye graphics that come with it.
Display driver by KurtE (`GC9A01A_t3n`). IMU gaze control and Teensy 4.1 / dual GC9A01A port by Bmonster Laboratory.
