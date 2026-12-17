# 230 V AC Status Inputs on X-DA8

Reading contactor, breaker and phase presence safely with a NORVI X1 CPU and an X-DA8 expansion module.

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/S3.png" width="500" alt="My image">

*Figure 1: Bench setup. NORVI X1 CPU (left), X-DA8 module (centre) and CHNT NC1-1810 contactor (right) with 230 V applied. Both status strips are green and LEDs 1 and 2 on the X-DA8 are lit.*

---

## Overview

This example shows how to read 230 V AC signals safely with a NORVI X1 CPU (ESP32-S3) and an X-DA8 expansion module (eight opto-isolated 230/110 V AC inputs, 1500 Vrms isolation, one shared neutral).

Two signals are monitored and shown as coloured status strips on the onboard display:

| Input | Signal | Description |
| --- | --- | --- |
| **AC1** (IN1) | Supply presence | Taken from the switched live of the socket. |
| **AC2** (IN2) | Contactor feedback | Live returned through the main pole of the contactor once it has pulled in. |

Comparing the two inputs tells you not only that power is present, but also that the contactor has really switched.

---

## Hardware Required

| Item | Notes |
| --- | --- |
| NORVI X1 CPU (CPU-ESPS3-X1) | ESP32-S3 host with onboard ST7789 display |
| NORVI X-DA8 | 8-channel 230/110 V AC opto-isolated input module |
| CHNT NC1-1810 contactor | 230 V AC coil, used for the test setup |
| Switched 230 V AC socket | Supplies the live and neutral |
| 1 A fuse (recommended) | In series with the live feed to AC1 / AC2 |
| RC snubber or varistor (recommended) | Across the coil terminals A1–A2 |
| USB cable | For programming and the Serial Monitor |

---

## Software Required

| Library | Header | Purpose |
| --- | --- | --- |
| Wire | `Wire.h` | I2C communication with the PCA9538 on the X-DA8 |
| LovyanGFX | `LovyanGFX.hpp` | ST7789 display initialisation and graphics |

Install **LovyanGFX** from the Arduino Library Manager. `Wire` is part of the ESP32 Arduino core.

---

## Safety

> **WARNING:** The X-DA8 terminals are 230 V live parts. Always switch off and verify that power is off before wiring.

- **Shared neutral is mandatory.** The eight inputs share a single neutral terminal (N). Never mix circuits from different phases or isolated AC sources on the same module. In this example AC1 and AC2 are fed from the same single-phase live and the neutral is common to the whole setup.
- Confirm that N is connected to the neutral of the same circuit before applying power.
- Check that the coil voltage marked on the contactor is 230 V AC before energising A1/A2.
- Route 230 V AC wiring separately from the low-voltage expansion bus and CPU wiring.
- Earth is left unconnected in this bench test only. In a real installation, connect protective earth according to local electrical codes.
- Perform initial tests with a multimeter.

---

## How It Works

The ESP32-S3 host reads the PCA9538 expander of the X-DA8 over the internal expansion bus (I2C: SDA = IO8, SCL = IO9). The expander reports the state of the eight opto-isolated inputs. The host inverts the active-low bits, debounces them and redraws the display.

```mermaid
flowchart TD
    A["Power ON"] --> B["Initialise hardware I2C, PCA9538 and SPI display"]
    B --> C["Initialise ST7789 display, draw static card layout"]
    C --> D["Read X-DA8 inputs (PCA9538 over I2C)"]
    D --> E["Invert active-low logic, stable ON/OFF debounce"]
    E --> F{"SUPPLY ON?"}
    F -->|No| G["SUPPLY strip red"]
    F -->|Yes| H["SUPPLY strip green"]
    G --> I{"CONTACTOR ON?"}
    H --> I
    I -->|No| J["CONTACTOR strip red"]
    I -->|Yes| K["CONTACTOR strip green"]
    J --> D
    K --> D
```
<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/S1.png" width="500" alt="My image">

*Figure 2: Firmware execution flow. The SUPPLY strip turns green when AC1 is live; the CONTACTOR strip is evaluated from AC2.*

### Active-low inputs

The X-DA8 opto-isolated inputs are **active-low**: when 230 V AC is present the PCA9538 bit reads `0`, and when absent it reads `1`. The sketch inverts this with `ACTIVE_LEVEL 0` to obtain an intuitive boolean.

### Channel mapping and debouncing

`CH_SUPPLY = 0` corresponds to AC1 and `CH_OUTPUT = 1` to AC2. A 40 ms scan window (`SCAN_WINDOW_MS`) covers more than two cycles at 50 Hz, and a 200 ms stable time (`STABLE_MS`) prevents contact bounce or opto decay from flickering the displayed state.

### Core reading logic

```cpp
#define SDA_PIN        8
#define SCL_PIN        9
#define DA8_ADDR       0x73
#define REG_INPUT      0x00

#define CH_SUPPLY      0
#define CH_OUTPUT      1
#define ACTIVE_LEVEL   0

#define SCAN_WINDOW_MS 40
#define STABLE_MS      200

bool readInputs(uint8_t &v) {
  Wire.beginTransmission(DA8_ADDR);
  Wire.write(REG_INPUT);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)DA8_ADDR, (uint8_t)1) != 1) return false;
  v = Wire.read();
  return true;
}
```

### Configuration options

| Define | Default | Description |
| --- | --- | --- |
| `DA8_ADDR` | `0x73` | I2C address of the X-DA8; must match DIP1/DIP2 |
| `ACTIVE_LEVEL` | `0` | Bit level that means "230 V present" (active-low) |
| `SCAN_WINDOW_MS` | `40` | Time window in which each input is sampled |
| `STABLE_MS` | `200` | Time a state must hold before the display changes |
| `BLINK_MS` | `500` | Blink period of the status dot in the header |

---

## Hardware Connections

### Interfaces and GPIO assignments

| Interface | Pins / address | Purpose |
| --- | --- | --- |
| I2C | SDA = GPIO 8, SCL = GPIO 9 | Communication with the X-DA8 PCA9538 expander |
| PCA9538 address | `0x73` (DIP1 = OFF, DIP2 = OFF) | Selected by the module DIP switches; matches `DA8_ADDR` |
| SPI display bus | SCLK = 12, MOSI = 11, MISO = 13 | Communication with the ST7789 display |
| Display control | CS = 45, DC = 46, RST = 47 | ST7789 chip select, data/command and reset |
| AC input terminals | AC1–AC8, N | 230 V AC opto-isolated inputs, shared neutral |

### I2C address selection

| DIP1 | DIP2 | Address |
| --- | --- | --- |
| ON | ON | `0x70` |
| OFF | ON | `0x71` |
| ON | OFF | `0x72` |
| OFF | OFF | **`0x73`** (default in code) |

### Wiring

As shown in Figure 3 and Figure 4, the live conductor leaves the switched socket and splits into three branches: one to the X-DA8 input **AC1**, one to the contactor coil terminal **A1**, and one to the main-pole input **1/L1**. The neutral goes to the coil terminal **A2** and to the X-DA8 **N** terminal.

When the socket is switched on, AC1 sees 230 V, which confirms that supply is present. At the same time the coil is energised, the contactor pulls in and the main pole 1/L1–2/T1 closes. This sends the live to AC2, so AC2 confirms that the contactor has really switched. If AC1 is live but AC2 stays dead, the contactor did not close.

| From | To | Purpose |
| --- | --- | --- |
| Socket live L (switched) | X-DA8 **AC1** | Supply-presence sense |
| Socket live L (switched) | Contactor coil **A1** | Energises the coil |
| Socket live L (switched) | Contactor **1/L1** | Live into the main pole |
| Contactor **2/T1** | X-DA8 **AC2** | Live only when the main pole is closed |
| Socket neutral N | Contactor coil **A2** | Coil return path |
| Socket neutral N | X-DA8 **N** | Common reference for all inputs |
| Earth E | Not connected | Bench test only (marked X in the diagram) |

```mermaid
flowchart LR
    S["Switched 230 V socket"] -->|"L: supply sense"| AC1["X-DA8 AC1"]
    S -->|"L"| A1["Contactor coil A1"]
    S -->|"L"| L1["Contactor 1/L1"]
    L1 -->|"main pole closes with coil"| T1["Contactor 2/T1"]
    T1 -->|"contactor feedback"| AC2["X-DA8 AC2"]
    S -->|"N"| A2["Contactor coil A2"]
    S -->|"N: common reference"| N["X-DA8 N"]
```
<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/S3.png" width="500" alt="My image">

*Figure 3: Signal chain between the socket, the contactor and the X-DA8.*

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/S2.png" width="500" alt="My image">

*Figure 4: Physical wiring diagram of the test setup. The switched live feeds AC1, the coil and 1/L1; terminal 2/T1 returns to AC2; neutral goes to the coil and to N. Earth is not connected (X).*

---

## Display and Status Logic

The onboard display shows a header and two status cards. The state is indicated by the **coloured strip** on the left edge of each card.

- **Header:** `230VAC DA8` on the left and a blinking dot on the right. The dot is green while the X-DA8 is online, grey during the blink-off phase, and orange if the X-DA8 stops responding.
- **SUPPLY card (IN1):** strip shows the state of AC1.
- **CONTACTOR card (IN2):** strip shows the state of AC2.

| Card | Strip colour | Meaning |
| --- | --- | --- |
| SUPPLY (IN1) | Green | 230 V present on AC1 |
| SUPPLY (IN1) | Red | No voltage on AC1 |
| CONTACTOR (IN2) | Green | Main pole closed; 230 V present on AC2 |
| CONTACTOR (IN2) | Red | Main pole open; no voltage on AC2 |
| Both cards | Orange | No valid reading; the X-DA8 is not responding |

| Figure 5a: Supply and contactor ON | Figure 5b: Supply and contactor OFF | Figure 5c: X-DA8 not connected |
| :---: | :---: | :---: |
| <img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/S6.jpg" width="400" alt="My image">| <img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/S6.jpg" width="400" alt="My image"> | <img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/S7.jpg" width="400" alt="My image">

| Both strips green | Both strips red | Both strips orange |

*Figure 5: Display states observed on the test setup, (a) supply and contactor ON, (b) supply and contactor OFF, (c) X-DA8 not connected.*

### Combined interpretation

| SUPPLY strip | CONTACTOR strip | Interpretation |
| --- | --- | --- |
| Green | Green | Normal operation: supply present and contactor closed |
| Green | Red | **Contactor fault:** supply present but the contactor did not pull in (open coil circuit, loose wiring) |
| Red | Green | **Abnormal:** supply lost but the contactor still reads closed (welded contact or back-feed) |
| Red | Red | System stopped / standby |

---

## Getting Started

1. Connect the NORVI X1 and X-DA8 according to the board documentation.
2. Open `NORVI_X_DA8_230V_AC_Status-Inputs.ino` in the Arduino IDE.
3. Select the correct ESP32-S3 board and install the **LovyanGFX** library.
4. Check that the DIP switches on the X-DA8 match `DA8_ADDR` (default `0x73`: DIP1 = OFF, DIP2 = OFF).
5. Compile and upload the sketch.
6. Open the Serial Monitor at **115200 baud**.
7. Confirm that the display initialises and the header dot blinks green.

---

## Testing

### Supply and contactor test

1. Switch the socket on. Both strips turn green and LEDs 1 and 2 on the X-DA8 light up (Figure 5a).
2. Switch the socket off. Both strips turn red within about 200–300 ms (Figure 5b).
3. To test the fault case, switch the socket off, remove the wire from coil terminal A1 and switch on again. The SUPPLY strip is green and the CONTACTOR strip is red because the coil is not energised. Restore the wire with the supply switched off.

### Expected Serial Monitor output

A line is printed each time the state changes:

```
Supply: ON | Contactor output: ON
Supply: OFF | Contactor output: OFF
Supply: ON | Contactor output: OFF
DA8 not responding
```

---

## Troubleshooting

| Symptom | Possible cause | Recommended check |
| --- | --- | --- |
| SUPPLY stays red with 230 V applied | AC1 wired to neutral or wrong terminal | Measure AC1 to N with a multimeter in AC range; confirm live on AC1 and neutral on N |
| SUPPLY turns red slowly | Opto decay / leakage | The software applies a 200 ms stable time; reduce `STABLE_MS` if a faster response is needed |
| Both strips stay red | X-DA8 N not connected or wrong | Confirm N is connected to the neutral of the same circuit |
| Both strips orange | X-DA8 not responding | Check that the module is seated on the expansion bus, its power LED is on, the I2C wiring (SDA 8, SCL 9) and the address |
| Reading always 0 or always 1 | I2C address mismatch | Verify DIP1/DIP2 match `DA8_ADDR` (default `0x73`) |
| Display blank | SPI configuration or power issue | Verify display power, SPI wiring (SCLK 12, MOSI 11, MISO 13, CS 45, DC 46, RST 47) and the LovyanGFX configuration |
| CONTACTOR always red | Main pole not closing or 2/T1 not wired to AC2 | Listen for the contactor click; check coil wiring A1/A2, the coil voltage rating and the 2/T1 to AC2 connection |
| SUPPLY green but CONTACTOR red | Contactor fault | Check coil continuity, A1/A2 wiring and mechanical operation |

---

## Electrical and Operational Considerations

- **Coil drive:** The X-DA8 only reads signals and cannot drive the contactor coil. In this setup the coil follows the switched socket; a relay output (for example an X-R8) can be added later for controlled switching.
- **Feedback contact:** The main pole 1/L1–2/T1 is used for feedback and carries only the small input current of AC2. A dedicated auxiliary contact is preferable when one is available.
- **Isolation rating:** The X-DA8 provides 1500 Vrms opto-isolation, but its terminals are still 230 V live parts.
- **Inductive load protection:** The coil is inductive; an RC snubber or varistor across A1–A2 is recommended.
- **Fuse protection:** A 1 A fuse in series with the live feed to AC1/AC2 is recommended.

> **Verify the complete electrical path.** Before connecting or operating a field load, verify the terminal assignment, common reference, supply voltage, load current and any required protection components against the hardware documentation.

---

## Q&A

**1. Can the X-DA8 switch the contactor on and off?**
No. The X-DA8 only reads signals; it cannot drive the contactor coil. In this setup the coil follows the switched socket. For controlled switching, add a relay output module such as the X-R8.

**2. Why does the PCA9538 read 0 when 230 V is present?**
The opto-isolated inputs are active-low: a live input reads `0` and a dead input reads `1`. The sketch handles this with `ACTIVE_LEVEL 0`, so the code works with simple ON/OFF values.

**3. Why does the display take a moment to change after I switch the socket?**
The sketch only accepts a new state after it has been stable for 200 ms (`STABLE_MS`). This prevents contact bounce and opto decay from flickering the display. Expect a change within about 200-300 ms, or lower `STABLE_MS` for a faster response.

**4. Both strips are orange. What does that mean?**
The X-DA8 is not responding on the I2C bus, so there is no valid reading. The Serial Monitor prints `DA8 not responding`. Check that the module is seated on the expansion bus, its power LED is on, the I2C wiring (SDA = 8, SCL = 9) and that DIP1/DIP2 match `DA8_ADDR`.

**5. Can I monitor more than two signals?**
Yes. The X-DA8 has eight inputs (AC1-AC8), but this sketch reads only bits 0 and 1. To add more, define extra channels, extend the loops in `scanInputs()` and add more cards in `drawScreen()`.

**6. Can I use more than one X-DA8?**
The DIP switches select one of four addresses (`0x70`-`0x73`), so each module needs a different address. Set a separate address constant in the sketch for each module you read.

**7. Can I use the contactor's auxiliary contact for feedback?**
Yes, and it is preferable. This example uses the main pole 1/L1-2/T1 because it is simple to wire, but a dedicated auxiliary contact (for example 13 NO / 14 NO) is a better feedback source when one is available. Feed the live through the auxiliary contact to AC2.

**8. Can I feed AC1 and AC2 from different phases?**
No. The eight inputs share one neutral terminal (N). Never mix circuits from different phases or isolated AC sources on the same module. Always connect N to the neutral of the same circuit as the inputs.

---

## Repository Contents

| File | Description |
| --- | --- |
| `NORVI_X_DA8_230V_AC_Status-Inputs.ino` | Arduino sketch for the NORVI X1 + X-DA8 |
| `images/` | Photos and wiring diagram used in this README |

---

## References

1. NORVI, *X-DA8 User Guide and Datasheet*: <https://norvi.io>
2. NORVI, *CPU-ESPS3-X1 User Guide*: <https://norvi.io>
3. NORVI, *X On-Board I/O Guide*: <https://norvi.io>
4. CHINT, *NC1 AC Contactor Datasheet*: <https://www.chintglobal.com>
5. LovyanGFX, *LovyanGFX Graphics Library*: <https://github.com/lovyan03/LovyanGFX>
6. NXP, *PCA9538 8-bit I2C-bus I/O Expander*: <https://www.nxp.com>
