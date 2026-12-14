# NORVI X-AV4 – 4 analog voltage inputs (0-10 V)

Node-RED flow and NORVI X1 firmware for the X-AV4 (4 analog inputs, 0-10 V). The dashboard shows: 4 voltage gauges (V), history chart, channel table (V, % of span, ADC count, status), online/offline indicator.

**Status: not yet tested on hardware.** The sketch passed PC tests against a simulated ADS1115 (37 checks, also with the channel order reversed), and the flow's function nodes were run in Node.js (16 checks). Nothing has run on a real X-AV4 or in Node-RED yet. The X-AV4 user guide only shows a short Adafruit-library example and tells you to confirm the gain and the scaling against the reference sketch on GitHub, which was not available. The scaling in this package therefore comes from the datasheet block diagram. Please check these **unverified** points with section 2 of the checklist: the input divider (3.3 kohm in series, 1.5 kohm to AGND) is drawn for the AIN4 channel only and is assumed to be the same on all four; AIN1-AIN4 are assumed to be ADS1115 inputs AIN0-AIN3; and the accuracy of the volts shown.

The X-AV4 is an **input** module, so the flow only reads. It measures four 0-10 V signals. Never apply more than 10 V to a channel (user guide), never connect a negative voltage, and do not connect current-loop (4-20 mA) signals to these inputs; use the X-AI4 for those.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-AV4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-AV4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |
| `flow-editor.png`, `dashboard.png` | Screenshots of the flow and the dashboard |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor av" width="500" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard av.png" width="500" alt="My image">

## Hardware

Seat the X-AV4 on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port and needs no separate supply. The four inputs are terminals AIN1-AIN4 with AGND as the common return (figure 1 of the user guide): connect the signal wire of the source or transmitter to AINx and its return to AGND. Keep the signal wiring away from AC and high-current wiring. The module is read over I2C (SDA = IO8, SCL = IO9) through an ADS1115 16-bit ADC. According to the datasheet block diagram each input has a 3.3 kohm series resistor and a 1.5 kohm resistor to AGND, so 10 V gives 3.125 V at the ADC. That also means an input loads the source with about 4.8 kohm, which is about 2 mA at 10 V (calculated from the diagram, not measured): the source must be able to drive that.

## I2C address

The ADS1115 address is set with the four DIP switches, one switch ON at a time:

| DIP 1 | DIP 2 | DIP 3 | DIP 4 | Address |
|---|---|---|---|---|
| ON | OFF | OFF | OFF | 0x49 |
| OFF | ON | OFF | OFF | 0x4B |
| OFF | OFF | ON | OFF | 0x4A |
| OFF | OFF | OFF | ON | 0x48 |

The user guide also says that the ADS1115 of the module is at 0x49. The sketch tries `ADS_ADDR` (default `0x49`) first and then scans 0x48-0x4B, so it should find the module whichever address it has. The Serial Monitor prints the address it found. The sketch reads **one** ADS1115. If an X-AI4 (also an ADS1115 at 0x48-0x4B) is on the same bus, give the two modules different addresses.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-AV4 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The Serial Monitor prints `HB n | CH1 5.000 V | CH2 0.000 V ...` once per second. No extra library is needed: the sketch talks to the ADS1115 directly. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `ADS_ADDR` | `0x49` | ADS1115 address tried first. 0x48-0x4B are scanned if it does not answer |
| `AVG_SAMPLES` | `8` | Conversions averaged per channel before the registers update (about 0.4 s for all four channels) |
| `DIVIDER` | `3.2` | Input divider ratio, (3.3 kohm + 1.5 kohm) / 1.5 kohm. From the datasheet diagram, not yet checked on hardware |
| `V_GAIN`, `V_OFFSET_MV` | `1.0`, `0.0` for each channel | Per-channel calibration: mV = reading × gain + offset. Use them after comparing with a reference meter |
| `ADS_CH` | `{0, 1, 2, 3}` | ADS1115 input read for terminals AIN1-AIN4. From the datasheet block diagram, not yet checked on hardware |

The ADC runs at ±6.144 V full scale (187.5 µV per count), the gain used by the example in the user guide.

## Import and settings

Import `NORVI X-AV4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read AV4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The only flow setting is at the top of the **Scale AV4 data** function: `HIGH_FAULT_V` (default 10.5), the level above which an input is reported as OVER RANGE.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/av4`.

| Widget | What it shows |
|---|---|
| Input status | One line with the status of CH1-CH4 |
| CH1-CH4 Voltage gauges | Voltage in V (0-12). Green from 0 to 10.5 V, red above. A channel that cannot be read parks its needle at 0 |
| Voltage history | History of the readable channels (last 10 minutes) |
| Connection | ONLINE while the module heartbeat is changing, OFFLINE if it stops for more than 5 seconds |
| AV4 Table | Voltage (V), position in the 0-10 V span (%), raw ADC count and status for each channel |

Status values: **OK**, **OVER RANGE** (above 10.5 V) and **NO COMM** (the X1 cannot talk to the ADS1115). 0 V is a valid reading, so there is no under-range status; a small negative reading is shown as 0. The readings show the voltage only. Converting volts to temperature, pressure, wind speed or other process values depends on your sensor and is not done in the flow.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 13, poll every 1 s.
Inputs: terminals AIN1-AIN4 = ADS1115 inputs AIN0-AIN3 (from the datasheet block diagram, not yet checked on hardware). ADS1115 address 0x49 by default; 0x48-0x4B are scanned.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Voltage CH1-CH4 | Input register | 0-3 | 4 | Unsigned 16-bit | ÷ 1000 → V | 10000 = 10.000 V (millivolts at the input). Negative readings are shown as 0. 65535 means the channel cannot be read |
| Raw ADC count CH1-CH4 | Input register | 4-7 | 4 | Signed 16-bit | none | Values above 32767 are negative (value − 65536). One count = 187.5 µV at the ADC (±6.144 V range). 0 when the channel cannot be read |
| Status CH1-CH4 | Input register | 8-11 | 4 | Unsigned 16-bit | none | 0 = OK, 65535 = the ADS1115 does not answer over I2C |
| Heartbeat | Input register | 12 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |

The voltage is `raw × 187.5 µV × DIVIDER × gain + offset` with `DIVIDER = 3.2` (from the datasheet diagram). Each register is the average of `AVG_SAMPLES` conversions (default 8). Registers show 65535 for all channels from power-up until the first average is ready, and again if the ADS1115 stops answering.

## Troubleshooting

If the Serial Monitor says the X-AV4 was not found, power down, reseat the module and check that no other module uses the same I2C address and that exactly one DIP switch is ON. If a reading is zero or flat, check that the source is connected between AINx and AGND and that it really outputs 0-10 V. If the readings are wrong by a constant factor, compare with a reference meter and correct `DIVIDER`, `V_GAIN` or `V_OFFSET_MV` (the user guide says the gain and the scaling must match the front-end circuit of the module). If a reading sags when you connect the source, the source cannot drive the input load of about 2 mA. If a channel shows the signal of another terminal, the channel order differs from `ADS_CH`: compare terminal and channel in test 2.6 of the checklist and change `ADS_CH`. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-AV4 - JSON.json` on a real NORVI X1 + X-AV4. Nothing in the AV4 package has run on hardware yet, so every result below is open.

Equipment: an adjustable 0-10 V DC source (a bench supply or a potentiometer from a 10 V supply) and a reference multimeter on the same terminals. Never apply more than 10 V to a channel; the ADS1115 behind the divider cannot take more than about 3.6 V (about 11.5 V at the input). Never apply a negative voltage.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| ADS1115 address found (Serial Monitor) | |
| Voltage source / meter used | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-AV4 (ADS1115) found at 0x.." (note the address), the IP address, and HB lines with voltages | | |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read AV4 shows green "active" | | |
| 1.3 | Modbus test tool: read 13 registers from address 0 | Values match the dashboard | | |
| 1.4 | Dashboard opens at `/dashboard/av4` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Change the DIP switches to another address (one switch ON) and restart | The sketch finds the module at the new address (Serial Monitor). Note the DIP setting and the address | | |

### 2. Inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected to CH1 | About 0.000 V (the 1.5 kohm resistor to AGND pulls the input low), status OK | | |
| 2.2 | Apply 2.5 V to CH1 | 2.5 V within about ±0.05 V, status OK, needle in the green zone | | Meter: |
| 2.3 | Apply 5 V to CH1 | 5.0 V within about ±0.05 V | | Meter: |
| 2.4 | Apply 10 V to CH1 | 10.0 V within about ±0.1 V, status OK, span 100 % | | Meter: |
| 2.5 | If the readings are off by a constant factor or offset | Note the readings. Adjust `V_GAIN` / `V_OFFSET_MV` (and check `DIVIDER`), re-flash and repeat 2.2-2.4 | | Corrections: |
| 2.6 | Repeat 2.2-2.4 on CH2, CH3 and CH4, one channel at a time with the others open | Only the channel with the signal changes, each matches its terminal AIN1-AIN4. If not, correct `ADS_CH` and note the real order here | | Real order: |
| 2.7 | Apply all four at once (for example 2, 4, 6, 8 V) | Four different readings, each on the right channel | | |
| 2.8 | Connect AIN1 to AGND with a wire | 0.000 V and status OK (0 V is a valid reading, not a fault) | | |
| 2.9 | Source loading: measure the source voltage with the module connected and at 10 V | The source stays at 10 V (the input draws about 2 mA). If it sags, the source is too weak for the input | | |
| 2.10 | Optional, outside the rated range, at your own risk: apply 10.6 V (not more) to one channel | The reading rises above 10.5 V and the status shows OVER RANGE. Do not exceed 10.6 V | | |
| 2.11 | Connect a real 0-10 V sensor or transmitter as in figure 1 of the user guide | The reading follows the process value | | Sensor: |
| 2.12 | Check the history chart while changing the signal | The line follows the readings, no gaps | | |
| 2.13 | Check the table | Voltage, span %, ADC count and status are consistent with the gauges | | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself and the readings return | | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and the dashboard works | | |
| 3.5 | Power down and remove the X-AV4, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows NO COMM for all channels | | |
| 3.6 | Power down, put the X-AV4 back, power up | The sketch finds the module and the readings return | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with a steady signal | No freezing, no errors in the Node-RED log, the reading stays within the accuracy of 2.2-2.4 | | Duration: |
| 4.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts or "not answering" messages | | |

### Summary

Overall result:

Issues found and fixes made:
