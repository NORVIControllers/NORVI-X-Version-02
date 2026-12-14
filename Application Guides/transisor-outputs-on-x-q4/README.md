# NORVI X1 + X-Q4: Solenoid Valve Control and Stack Light with PWM Dimming

This application demonstrates local output control using a **NORVI X1-CPU** with an **X-Q4** expansion module. The firmware provides one digital ON/OFF output, one variable PWM output, and a three-state status indicator (stack light) on the onboard touchscreen.

<img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/norvi_x1_xq4_full_setup.jpg" width="200" alt="My image">

*Figure 1: NORVI X1, X-Q4 and 12VDC solenoid complete working setup.*

## Overview

| Output | Pin | Function |
|---|---|---|
| **TR4** | GPIO 35 | Digital output switched ON or OFF from a touchscreen button |
| **TR3** | GPIO 41 | PWM output adjusted using a touchscreen slider or four presets |

- **Display:** ST7789 TFT (240 × 320) driven over SPI
- **Touch:** CST816S capacitive controller over I2C (address `0x15`)
- **PWM:** ESP32 LEDC peripheral, 1 kHz, 8-bit resolution
- **Extras:** gamma correction, touch-drag handling, preset selection, partial display updates

## Hardware Interfaces

| Interface | Pins / address | Purpose |
|---|---|---|
| I2C | SDA GPIO 8, SCL GPIO 9 | CST816S touch controller |
| SPI display bus | SCLK 12, MOSI 11, MISO 13 | ST7789 display |
| Display control | CS 45, DC 46, RST 47 | Chip select, data/command, reset |
| Digital output | TR4 / GPIO 35 | HIGH = ON, LOW = OFF |
| PWM output | TR3 / GPIO 41 | LEDC PWM dimming output |

> **Check before connecting a load:** confirm the X-Q4 output-stage voltage and current ratings against the NORVI hardware documentation before connecting a valve, pump or any other load.

## Touchscreen Interface

<img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/norvi_x1_xq4_touchscreen.jpg" width="200" alt="My image">

*Figure 2: Touchscreen interface showing the TR4 digital control, TR3 PWM slider and presets, and output status.*

The screen has a display indicator area on the left and two output-control areas on the right:

1. **Header:** identifies the application as NORVI X-Q4 outputs.
2. **Display indicator:** red, orange and green lamps with a status word.
3. **TR4 control:** a touch button that toggles the digital output ON/OFF.
4. **TR3 PWM panel:** the selected percentage, a horizontal slider and four preset buttons (0%, 25%, 50%, 100%).

The static background, header, stack-light housing and PWM panel are drawn once during setup. During operation, `updateDisplay()` compares cached values with the current output states and redraws only the areas that changed.

## TR4 Digital ON/OFF Control

TR4 is an active-HIGH digital output on GPIO 35.

| Command state | GPIO 35 | Meaning |
|---|---|---|
| ON | HIGH | Output active |
| OFF | LOW | Output inactive |

At startup GPIO 35 is configured as an output and driven LOW. A 150 ms action interval is applied to the toggle to reduce repeated switching from a sustained or rapidly repeated touch.

## TR3 PWM Dimming

### PWM Configuration

| Parameter | Setting | Description |
|---|---|---|
| Output pin | GPIO 41 | TR3 PWM output |
| PWM frequency | 1,000 Hz | One thousand PWM periods per second |
| Resolution | 8 bit | Duty value from 0 to 255 |
| User setting | 0–100 % | Percentage selected by slider or preset |
| Gamma correction | Enabled | Maps percentage to a nonlinear duty value |

PWM is configured in `pwmInit()`. Conditional compilation selects the correct LEDC API for Arduino-ESP32 Core 2.x or 3.x.

### Duty Cycle and Gamma Correction

With gamma correction enabled, a selected percentage *P* (0–100) is converted to an 8-bit duty value *D*:

```
D = floor( (P / 100)^2 × 255 )
```

| Selected level | Approx. duty value | Comment |
|---|---|---|
| 0 % | 0 | PWM output inactive |
| 25 % | 15 | Low duty setting |
| 50 % | 63 | Mid-range setting |
| 75 % | 143 | Upper mid-range setting |
| 100 % | 255 | Full duty |

If `USE_GAMMA` is set to `0`, the sketch uses a linear mapping from percentage to the 0–255 duty range.

### Slider and Presets

Touching inside the slider zone starts a drag. The touch X coordinate is converted to a percentage:

```
P = ((x - x0) × 100) / W
```

where *x* is the current touch X coordinate, *x0* is the slider's left coordinate and *W* is the slider width. `setPwm()` constrains the result to 0–100.

The four presets (0 %, 25 %, 50 %, 100 %) update the PWM percentage and the physical output. The selected preset is highlighted in amber. If the slider is set to a value that does not match a preset, no preset is highlighted.

### Observed Water-Output Response

Photographs from practical testing at different TR3 PWM settings are included as test evidence.

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/gpt_3.png" width="500" alt="My image">

*Figure 3: Water output observed at the 50% TR3 PWM setting.*

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/gpt_2.png" width="500" alt="My image">

*Figure 4: Water output observed at the 100% TR3 PWM setting.*

## Display Indicator (Stack Light) Logic

The indicator is calculated from the combined state of TR4 and TR3. The system is **active** if TR4 is ON or the TR3 percentage is greater than zero:

```
Active = TR4_ON  OR  (P_TR3 > 0)
```

| Indicator | Status | Condition |
|---|---|---|
| **Green** | Online | TR4 is ON, or TR3 is set above 0 % |
| **Orange** | Idle | Both outputs are OFF and the idle timeout has not elapsed |
| **Red** | Offline | Both outputs have been inactive for more than 60 seconds |

The idle timer starts when the system changes from active to inactive (or during setup if both outputs start inactive). The timeout is 60 × 1000 = 60,000 ms and uses the non-blocking `millis()` timer, so the main loop is never paused. When either output becomes active, the indicator returns to green immediately.

## Touch Processing

The CST816S is read over I2C at address `0x15`: six bytes starting at register `0x01`, from which the coordinates and finger count are extracted. Coordinate swap and flip options (`TOUCH_SWAP_XY`, `TOUCH_FLIP_X`, `TOUCH_FLIP_Y`) are compile-time settings for different display orientations.

- Touch polling is rate-limited to roughly one poll every 15 ms.
- A touch is treated as released after three consecutive polls with no touch, so a single missed read does not end a slider drag.

**Interaction sequence**

1. A new touch is detected and its X/Y coordinates are read.
2. A touch inside the TR4 button toggles the digital output (subject to the 150 ms interval).
3. A touch inside a preset button selects that PWM percentage.
4. A touch inside the slider zone starts a drag and the PWM percentage follows the touch X coordinate.
5. While dragging, further coordinates keep updating the PWM setting.
6. After three consecutive empty reads the touch is released and the drag ends.

## Firmware Functions

| Function | Responsibility |
|---|---|
| `touchInit()` | Sends the touch-controller initialisation command |
| `readTouch()` | Reads touch presence and X/Y coordinates from the CST816S |
| `pwmInit()` | Configures the LEDC PWM channel or pin, depending on core version |
| `pwmWrite()` | Writes the 8-bit PWM duty value |
| `calcLight()` | Determines Online, Idle or Offline status and manages the idle timer |
| `drawStackLight()` | Draws the three lamps and status label |
| `drawTr2()` | Draws the TR4 ON/OFF button |
| `drawPwmDynamic()` | Updates the PWM percentage, slider and preset buttons |
| `updateDisplay()` | Refreshes only the display sections whose state has changed |
| `setTr2()` | Sets the TR4 digital output HIGH or LOW |
| `setPwm()` | Constrains the percentage, applies gamma correction and updates PWM |
| `handleTouch()` | Polls the touchscreen and manages touch-down, drag and release |
| `setup()` / `loop()` | Initialise the hardware and run the application continuously |

`setup()` starts Serial, initialises I2C, configures the digital and PWM outputs, starts SPI and the display, initialises the touch controller, sets the idle timer and draws the static interface. The main loop handles touch, then refreshes the display to reflect any changed output or status values.

## Software Requirements

| Library / framework | Header | Purpose |
|---|---|---|
| Arduino-ESP32 core | `Arduino.h` | GPIO, timing, Serial and LEDC PWM functions |
| Wire | `Wire.h` | I2C communication with the touch controller |
| SPI | `SPI.h` | SPI bus for the TFT display |
| LovyanGFX | `LovyanGFX.hpp` | ST7789 display initialisation and graphics rendering |

The sketch includes compatibility branches for Arduino-ESP32 Core 2.x and 3.x. Select the one that matches your installed board package.

## Getting Started

1. Connect the NORVI X1 and X-Q4 hardware according to the board documentation.
2. Open the sketch in Arduino IDE.
3. Select the correct board target and install **LovyanGFX** if it is not already available.
4. Compile and upload the firmware.
5. Open the Serial Monitor at **115200 baud**.
6. Confirm that the display initialises and the touchscreen responds.

## Functional Testing

**TR4 digital output**

1. Confirm TR4 starts OFF after initialisation.
2. Touch the TR4 button and verify it changes to ON.
3. Confirm GPIO 35 changes to HIGH using an appropriate measurement method.
4. Touch the button again and verify TR4 returns to OFF and GPIO 35 returns LOW.

**TR3 PWM output**

1. Confirm TR3 starts at 0 %.
2. Select the 25 %, 50 % and 100 % presets in turn.
3. Verify the displayed percentage and PWM output change accordingly.
4. Drag the slider through its range and confirm the displayed percentage follows the touch position.
5. Use an oscilloscope or logic analyser to verify the PWM frequency and duty waveform at GPIO 41.
6. If a water-control device is connected, record the actual percentage and observed water output for each test condition.

## Troubleshooting

| Symptom | Possible cause | Recommended check |
|---|---|---|
| Display remains blank | SPI pin assignment, panel configuration or power issue | Verify display power, SPI wiring, CS, DC, reset and LovyanGFX configuration |
| Touchscreen does not respond | I2C wiring, address or coordinate orientation | Check SDA/SCL, address 0x15, touch initialisation and Serial coordinate output |
| Touch position is incorrect | Touch/display coordinate orientation differs | Test `TOUCH_SWAP_XY`, `TOUCH_FLIP_X` and `TOUCH_FLIP_Y` |
| TR4 does not switch | GPIO assignment or output-stage wiring issue | Verify GPIO 35 configuration, output mapping and load wiring |
| TR3 does not produce PWM | LEDC setup or pin/output configuration issue | Check GPIO 41, Arduino-ESP32 core compatibility and PWM initialisation |
| PWM level appears non-linear | Gamma correction is enabled | Expected with `USE_GAMMA 1`; compare measured duty with the conversion formula |
| Slider stops responding during a drag | Touch reads are being missed or the touch zone is not aligned | Check raw touch coordinates and slider-zone calibration |
| Display indicator does not reach red | An output remains active, or the idle interval has not elapsed | Confirm TR4 is OFF, TR3 is 0 %, and allow more than 60 seconds |
| Water output does not change as expected | Load, driver, pressure or hydraulic characteristics | Verify the electrical output first, then test the connected device and measure flow independently |

## Electrical and Operational Considerations

- **Output compatibility:** confirm the X-Q4 output-stage voltage and current ratings before connecting a valve, pump or other load. Do not assume a GPIO signal can directly drive a high-current device.
- **PWM measurement:** the configured signal is 1 kHz at 8-bit resolution. Verify the actual waveform at the output terminal during commissioning.
- **Gamma mapping:** the on-screen percentage is the requested control percentage. With gamma enabled it is not numerically equal to the raw 8-bit duty fraction.
- **Water-flow calibration:** the firmware does not measure water flow. Any relationship between PWM setting and delivered water must be established by testing the connected system.
- **Power-up behaviour:** TR4 starts OFF and TR3 at 0 %. These states are not restored from non-volatile storage.
- **Idle indication:** red means both outputs have been inactive for more than one minute. It is a software status indication, not confirmation of the controller's network or power status.

## FAQ

**1. Which outputs does this application control, and how?**
TR4 (GPIO 35) is a digital ON/OFF output toggled by a touchscreen button. TR3 (GPIO 41) is a PWM output set with a touchscreen slider or one of four presets (0 %, 25 %, 50 %, 100 %).

**2. Why does 50 % on the screen not give a 50 % duty cycle?**
Gamma correction is enabled by default (`USE_GAMMA 1`). The duty value is calculated as `floor((P / 100)^2 × 255)`, so 50 % gives a duty value of about 63 out of 255 instead of about 128. Set `USE_GAMMA` to `0` for a linear mapping.

**3. What PWM frequency and resolution are used?**
1 kHz at 8-bit resolution, generated by the ESP32 LEDC peripheral. Duty values range from 0 to 255.

**4. Can I connect a solenoid valve or pump directly to the outputs?**
Check the X-Q4 output-stage voltage and current ratings in the NORVI hardware documentation first. Do not assume a GPIO signal can directly drive a high-current load. The setup in Figure 1 uses a 12 VDC solenoid.

**5. Why does the stack light turn red?**
Red (Offline) appears when TR4 has been OFF and TR3 has been at 0 % for more than 60 seconds. Orange (Idle) is shown during those first 60 seconds, and green (Online) returns immediately when either output becomes active.

**6. Are the output settings saved after a power cycle?**
No. TR4 starts OFF and TR3 starts at 0 % every time. Nothing is restored from non-volatile storage.

**7. The touch position is wrong or mirrored. How do I fix it?**
The touch and display orientations may differ. Try the compile-time options `TOUCH_SWAP_XY`, `TOUCH_FLIP_X` and `TOUCH_FLIP_Y`, and check the raw coordinates on the Serial Monitor (115200 baud).

**8. Does the firmware measure or control the actual water flow?**
No. It only controls the TR4 and TR3 outputs. The relationship between PWM percentage and delivered water depends on the valve, pressure and hydraulics, so it must be established by testing the connected system.

## References

1. Espressif Systems, *Arduino-ESP32 Documentation*: <https://docs.espressif.com/projects/arduino-esp32/en/latest/>
2. Espressif Systems, *LED Control (LEDC) – ESP-IDF Programming Guide*: <https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/ledc.html>
3. LovyanGFX, *LovyanGFX Graphics Library*: <https://github.com/lovyan03/LovyanGFX>
4. NORVI, *NORVI Industrial Controllers and Hardware Documentation*: <https://norvi.io>
