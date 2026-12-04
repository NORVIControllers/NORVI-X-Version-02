# NORVI X-AI4 – 4 current-loop inputs (4-20 mA / 0-20 mA)

Node-RED flow and NORVI X1 firmware for the X-AI4 (4 current-loop inputs, 4-20 mA / 0-20 mA). The dashboard shows: 4 current gauges (mA), history chart, channel table (mA, % of span, ADC count, status), online/offline indicator.

**Status: tested on hardware.** The tester reported that every row of the AI4 checklist passed with no changes to the sketch or flow (meter readings and times were not recorded). The sketch also passed PC tests (33 checks, also with remapped channels) against a simulated ADS1115 and the flow's function nodes were run in Node.js, and the dashboard has run in Node-RED against a real X-AI4. The mA scaling comes from the datasheet block diagram; the checklist, including the over-range test 2.8, was reported as passed.

The X-AI4 is an **input** module, so the flow only reads. It measures four current loops (4-20 mA or 0-20 mA). Never apply more than 20 mA to a channel, and do not connect voltage signals to the inputs.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-AI4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-AI4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor.png" width="1000" alt="My image">

## Hardware

Seat the X-AI4 on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port and needs no separate supply for its logic. The four inputs are terminals AIN1-AIN4 with AGND as the common return. Wire a 2-wire transmitter or a 3-wire sensor as shown in figures 1 and 2 of the X-AI4 user guide (the loop supply is the X1's 24 V; the sensor must be wired into the loop in series with the input). The module is read over I2C (SDA = IO8, SCL = IO9) through an ADS1115 16-bit ADC. According to the datasheet block diagram each input has a 5 ohm shunt and an x20 amplifier, so 20 mA gives 2.0 V at the ADC.

## I2C address

The user guide lists 0x48-0x4B for the DIP switch settings and also says that the ADS1115 is at 0x49. The sketch tries `ADS_ADDR` (default `0x49`) first and then scans 0x48-0x4B, so it should find the module whichever address it has. The Serial Monitor prints the address it found.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-AI4 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The Serial Monitor prints `HB n | CH1 4.00 mA | CH2 12.00 mA ...` once per second. No extra library is needed: the sketch talks to the ADS1115 directly. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `ADS_ADDR` | `0x49` | ADS1115 address tried first. 0x48-0x4B are scanned if it does not answer |
| `AVG_SAMPLES` | `8` | Conversions averaged per channel before the registers update (about 0.4 s for all four channels) |
| `MA_PER_VOLT` | `10.0` | mA per volt at the ADC (1 / (5 ohm x 20)). From the datasheet diagram, not yet checked on hardware |
| `MA_GAIN`, `MA_OFFSET` | `1.0`, `0.0` for each channel | Per-channel calibration: mA = reading x gain + offset. Use them after comparing with a reference meter |
| `ADS_CH` | `{0, 1, 2, 3}` | ADS1115 input read for terminals AIN1-AIN4. From the datasheet block diagram, not yet checked on hardware |

## Import and settings

Import `NORVI X-AI4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read AI4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The settings for 4-20 mA or 0-20 mA are at the top of the **Scale AI4 data** function: `MODE_4_20` (default `true`), `LOW_FAULT_MA` (3.8) and `HIGH_FAULT_MA` (20.5). For 0-20 mA inputs set `MODE_4_20` to `false`, otherwise every reading below 3.8 mA shows as UNDER RANGE.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/ai4`.

| Widget | What it shows |
|---|---|
| Input status | One line with the status of CH1-CH4 |
| CH1-CH4 Current gauges | Current in mA (0-24). Green from 3.8 to 20.5 mA, red outside. A channel that cannot be read parks its needle at 0 |
| Current history | History of the readable channels (last 10 minutes) |
| Connection | ONLINE while the module heartbeat is changing, OFFLINE if it stops for more than 5 seconds |
| AI4 Table | Current (mA), position in the 4-20 mA span (%), raw ADC count and status for each channel |

Status values: **OK**, **UNDER RANGE** (below 3.8 mA in 4-20 mA mode: broken wire or no signal), **OVER RANGE** (above 20.5 mA) and **NO COMM** (the X1 cannot talk to the ADS1115). The readings show the current only. Converting mA to pressure, level or flow depends on your transmitter's range and is not done in the flow.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 13, poll every 1 s.
Inputs: terminals AIN1-AIN4 = ADS1115 inputs AIN0-AIN3 (from the datasheet block diagram; order reported correct on hardware). ADS1115 address 0x49 by default; 0x48-0x4B are scanned.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Current CH1-CH4 | Input register | 0-3 | 4 | Unsigned 16-bit | ÷ 100 → mA | 2000 = 20.00 mA. Negative readings are shown as 0. 65535 means the channel cannot be read |
| Raw ADC count CH1-CH4 | Input register | 4-7 | 4 | Signed 16-bit | none | Values above 32767 are negative (value − 65536). One count = 125 µV at the ADC (±4.096 V range). 0 when the channel cannot be read |
| Status CH1-CH4 | Input register | 8-11 | 4 | Unsigned 16-bit | none | 0 = OK, 65535 = the ADS1115 does not answer over I2C |
| Heartbeat | Input register | 12 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |

The mA value is `raw × 125 µV × MA_PER_VOLT × gain + offset` with `MA_PER_VOLT = 10` (5 ohm shunt, x20 amplifier, from the datasheet diagram). Each register is the average of `AVG_SAMPLES` conversions (default 8). Registers show 65535 for all channels from boot until the first average is ready, and again when the module stops answering (after 3 failed I2C transfers in a row); the sketch looks for the module again once per second. The sketch does not classify readings: the 4-20 mA fault levels (UNDER RANGE below 3.8 mA, OVER RANGE above 20.5 mA) are applied in the Node-RED flow. The ADC range is ±4.096 V (about 40 mA), so the ADC itself does not clip at 20.5 mA; the real limit is what the module's amplifier can output (not yet checked on hardware).

## Troubleshooting

If the Serial Monitor says the X-AI4 was not found, power down, reseat the module and check that no other module uses the same I2C address. If a reading is zero or flat, check that the transmitter is powered and that the loop is closed through the input. If a channel reads about 0 mA with a connected transmitter, check the polarity. If the readings are off by a constant factor, compare with a reference meter and adjust `MA_GAIN` / `MA_OFFSET` (and check `MA_PER_VOLT` against the shunt and gain of your module revision). If the wrong channel responds, change `ADS_CH`.

## Test checklist

Test the flow `NORVI X-AI4 - JSON.json` on a real NORVI X1 + X-AI4. All rows were reported as passed by the tester after running them on hardware. Meter readings, times and tool versions were not recorded.

Equipment: a 4-20 mA source or loop calibrator is best. Alternatively a real 4-20 mA transmitter and a reference multimeter in series in the loop. Never apply more than 20 mA to a channel.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| ADS1115 address found (Serial Monitor) | |
| Current source / meter used | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-AI4 (ADS1115) found at 0x.." (note the address), the IP address, and HB lines with mA values or NO COMM for unconnected channels | PASS | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | PASS | Reported by the tester; values and times not recorded |
| 1.2 | Set IP in the Modbus client, Deploy | Read AI4 shows green "active" | PASS | Reported by the tester; values and times not recorded |
| 1.3 | Modbus test tool: read 13 registers from address 0 | Values match the dashboard | PASS | Reported by the tester; values and times not recorded |
| 1.4 | Dashboard opens at `/dashboard/ai4` | All widgets visible | PASS | Reported by the tester; values and times not recorded |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | PASS | Reported by the tester; values and times not recorded |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | PASS | Reported by the tester; values and times not recorded |
| 1.7 | Change the DIP switches to another address and restart | The sketch finds the module at the new address (Serial Monitor). Note the DIP setting and the address | PASS | Reported by the tester; values and times not recorded |

### 2. Inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected to CH1 | CH1 shows about 0 mA and UNDER RANGE (4-20 mA mode) | PASS | Reported by the tester; values and times not recorded |
| 2.2 | Apply 4 mA to CH1 | 4.00 mA within about ±0.05 mA, status OK, needle in the green zone | PASS | Reported by the tester, all four channels; meter readings and method not recorded |
| 2.3 | Apply 12 mA to CH1 | 12.00 mA within about ±0.05 mA | PASS | Reported by the tester, all four channels; meter readings and method not recorded |
| 2.4 | Apply 20 mA to CH1 | 20.00 mA within about ±0.05 mA, status OK | PASS | Reported by the tester, all four channels; meter readings and method not recorded |
| 2.5 | If the readings are off by a constant factor or offset | Note the readings. Adjust `MA_GAIN` / `MA_OFFSET` (and check `MA_PER_VOLT`), re-flash and repeat 2.2-2.4 | PASS | No correction needed: MA_GAIN / MA_OFFSET unchanged. Reported by the tester |
| 2.6 | Repeat 2.2-2.4 on CH2, CH3 and CH4, one channel at a time with the others open | Only the channel with the signal changes, each matches its terminal AIN1-AIN4. If not, correct `ADS_CH` and note the real order here | PASS | Reported by the tester, all four channels; meter readings and method not recorded |
| 2.7 | Apply all four at once (for example 4, 8, 12, 16 mA) | Four different readings, each on the right channel | PASS | Reported by the tester; values and times not recorded |
| 2.8 | Apply 22 mA (not more) to one channel | The reading rises above 20.5 mA (about 22 mA) and the status shows OVER RANGE. If the reading stops below 20.5 mA, the module's amplifier is clipping: note the value, the status cannot show OVER RANGE then and the limit in the flow needs lowering | PASS | Reported by the tester; values and times not recorded |
| 2.9 | Apply 3 mA to one channel | Status UNDER RANGE | PASS | Reported by the tester; values and times not recorded |
| 2.10 | Set `MODE_4_20` to `false` in Scale AI4 data, Deploy, apply 0 mA | 0.00 mA shows as OK (not UNDER RANGE). Set it back afterwards | PASS | Reported by the tester; values and times not recorded |
| 2.11 | Connect a real 2-wire transmitter as in figure 1 of the user guide | The reading follows the process value | PASS | Transmitter: |
| 2.12 | Check the history chart while changing the signal | The line follows the readings, no gaps | PASS | Reported by the tester; values and times not recorded |
| 2.13 | Check the table | Current, span %, ADC count and status are consistent with the gauges | PASS | Reported by the tester; values and times not recorded |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | PASS | Reported by the tester; values and times not recorded |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself | PASS | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself and the readings return | PASS | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and the dashboard works | PASS | Reported by the tester; values and times not recorded |
| 3.5 | Power down and remove the X-AI4, power up the X1 without it | Serial Monitor says NOT FOUND, dashboard shows NO COMM for all channels. Never remove the module while powered | PASS | Reported by the tester; values and times not recorded |
| 3.6 | Power down, put the X-AI4 back, power up | The sketch finds the module and the readings return | PASS | Reported by the tester; values and times not recorded |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with a steady signal | No freezing, no errors in the Node-RED log, the reading stays within the accuracy of 2.2-2.4 | PASS | Duration: |
| 4.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts or "not answering" messages | PASS | Reported by the tester; values and times not recorded |

### Summary

Overall result: PASS, reported by the tester. No firmware or flow changes were needed after the hardware tests.

Issues found and fixes made:
