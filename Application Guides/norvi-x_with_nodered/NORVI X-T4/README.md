# NORVI X-T4 – 4 thermistor inputs (10 kΩ NTC)

Node-RED flow and NORVI X1 firmware for the X-T4 (4 temperature inputs for 2-wire 10 kΩ NTC thermistors, read by an ADS1115). The dashboard shows: 4 temperature gauges (°C), history chart, channel table (temperature, resistance, ADC voltage, status), online/offline indicator.

**Status: not yet tested on hardware.** The sketch passed PC tests against a simulated ADS1115 (27 checks, including the -40 °C and +125 °C ends of the range, open and short inputs, a missing module and a changed I2C address), and the flow's function nodes were run in Node.js (11 checks). Nothing has run on a real X-T4 or in Node-RED yet. The X-T4 datasheet and user guide do not give the input circuit in detail, and the test sketch from the NORVI GitHub repository was not available. The conversion in this package therefore rests on the datasheet block diagram and on the user guide text. Please check these **unverified** points with section 2 of the checklist: which side of the divider the thermistor is on (assumed: 3.3 V, thermistor between TMn+ and TMn-, ADC input at TMn-, fixed 10 kΩ to AGND), that the fixed resistor is 10 kΩ on all four channels (the diagram draws it on one channel only), that the divider is fed from 3.3 V, and that terminals CH1-CH4 are ADS1115 inputs AIN0-AIN3.

The X-T4 is an **input** module, so the flow only reads. Connect only passive 2-wire NTC thermistors (10 kΩ at 25 °C, B about 3950 K). The module supplies the excitation itself: never apply an external voltage to the inputs, and do not connect RTDs, 0-10 V or 4-20 mA signals (use the X-RTD4, X-AV4 or X-AI4 for those).

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-T4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-T4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |
| `flow-editor.png`, `dashboard.png` | Screenshots of the flow and the dashboard |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor t4.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard t4.png" width="1000" alt="My image">

## Hardware

Seat the X-T4 on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port and needs no separate supply (40 mA at 24 V). Connect each thermistor with its two leads across the pair TMn+ / TMn- of its channel (terminals 1-2, 3-4, 5-6 and 7-8, figure 1 of the user guide); AGND (terminal 9) is the shared analog ground. A 2-wire NTC has no polarity of its own, so the two leads can be swapped. Keep the sensor wiring short and away from AC, relay and motor wiring. For long runs use shielded twisted-pair cable and ground the shield at one end only. Measure each thermistor with a multimeter at a known temperature before wiring it (about 10 kΩ at 25 °C). The module is read over I2C (SDA = IO8, SCL = IO9) through an ADS1115 16-bit ADC.

**How the reading is made (assumed from the datasheet block diagram).** Each channel is a voltage divider fed from 3.3 V: the thermistor from TMn+ to TMn-, and a fixed 10 kΩ resistor from TMn- (the ADC input) to AGND. The ADC voltage is `V = 3.3 V × 10 kΩ / (10 kΩ + Rt)`, so the voltage rises when the thermistor warms up. With a 10 kΩ thermistor at 25 °C the ADC sees 1.650 V. The sketch turns the voltage back into the thermistor resistance `Rt = 10 kΩ × (3.3 V − V) / V` and then into a temperature with the Beta equation `1/T = 1/T0 + ln(Rt/R0) / B` (T0 = 25 °C, R0 = 10 kΩ, B = 3950 K).

## I2C address

The ADS1115 address is set with the four DIP switches, one switch ON at a time:

| DIP 1 | DIP 2 | DIP 3 | DIP 4 | Address |
|---|---|---|---|---|
| ON | OFF | OFF | OFF | 0x49 |
| OFF | ON | OFF | OFF | 0x4B |
| OFF | OFF | ON | OFF | 0x4A |
| OFF | OFF | OFF | ON | 0x48 |

The datasheet picture shows DIP 4 ON (0x48) as the factory setting, and the user guide says that the ADS1115 of the module is at 0x48. The sketch tries `ADS_ADDR` (default `0x48`) first and then scans 0x48-0x4B, so it should find the module whichever address it has. The Serial Monitor prints the address it found. The sketch reads **one** ADS1115. If an X-AI4 or X-AV4 (also an ADS1115 at 0x48-0x4B) is on the same bus, give the modules different addresses. The Serial Monitor only shows the first ADS1115 it finds, so check that it is the X-T4 (readings that follow a thermistor).

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-T4 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The Serial Monitor prints `HB n | CH1 25.0 C (10.00 kohm, 1.650 V) | CH2 OPEN ...` once per second. No extra library is needed: the sketch talks to the ADS1115 directly. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `ADS_ADDR` | `0x48` | ADS1115 address tried first. 0x48-0x4B are scanned if it does not answer |
| `AVG_SAMPLES` | `8` | Conversions averaged per channel before the registers update (about 0.4 s for all four channels) |
| `THERMISTOR_HIGH_SIDE` | `true` | `true`: thermistor on the 3.3 V side, fixed resistor to AGND (assumed). `false`: the other way round. Set it to `false` if a low-value resistor reads cold and a high-value one reads hot (checklist 2.3) |
| `VREF_V` | `3.3` | Supply of the divider in V |
| `R_FIXED` | `10000` | Fixed resistor of the divider in ohm |
| `R_NOMINAL`, `T_NOMINAL_C`, `B_VALUE` | `10000`, `25`, `3950` | Thermistor data: resistance at the reference temperature, that temperature, and the B value. Use the values of your sensor if it is not a 10 kΩ / B3950 type |
| `T_OFFSET_C` | `0.0` for each channel | Per-channel correction in °C, added to the result. Use it after comparing with a reference thermometer |
| `V_OPEN_MV`, `V_SHORT_MV` | `30`, `3250` | ADC voltage limits (mV) beyond which an input is reported OPEN or SHORT. They correspond to about −53 °C and +160 °C, outside the sensor range |
| `ADS_CH` | `{0, 1, 2, 3}` | ADS1115 input read for channels 1-4. From the datasheet block diagram, not yet checked on hardware |

The ADC runs at ±4.096 V full scale (125 µV per count). The input cannot go above the 3.3 V supply, so this range is enough.

## Import and settings

Import `NORVI X-T4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read T4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The flow has no other settings. The gauge colours (green up to 80 °C, amber to 110 °C, red above) can be changed in the gauge nodes.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/t4`.

| Widget | What it shows |
|---|---|
| Input status | One line with the status of CH1-CH4 |
| CH1-CH4 Temperature gauges | Temperature in °C (−40 to 125). Green up to 80 °C, amber from 80 °C, red from 110 °C. A channel with no valid reading parks its needle at −40 |
| Temperature history | History of the channels with a valid reading (last 10 minutes) |
| Connection | ONLINE while the module heartbeat is changing, OFFLINE if it stops for more than 5 seconds |
| T4 Table | Temperature (°C), thermistor resistance (kΩ), voltage at the ADC input (V) and status for each channel |

Status values: **OK**, **OPEN** (no sensor connected or a broken wire), **SHORT** (the inputs are shorted) and **NO COMM** (the X1 cannot talk to the ADS1115). For an open or shorted channel the temperature is not shown, but the ADC voltage still is, which helps to find the fault.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 17, poll every 1 s.
Inputs: channels 1-4 = terminals TM1-TM4 = ADS1115 inputs AIN0-AIN3 (from the datasheet block diagram, not yet checked on hardware). ADS1115 address 0x48 by default; 0x48-0x4B are scanned.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Temperature CH1-CH4 | Input register | 0-3 | 4 | Signed 16-bit | ÷ 10 → °C | 250 = 25.0 °C. Values above 32767 are negative (value − 65536). −32768 (0x8000) means no valid reading |
| Resistance CH1-CH4 | Input register | 4-7 | 4 | Unsigned 16-bit | × 10 → Ω | 1000 = 10 kΩ. Limited to 655.34 kΩ. 65535 means no valid reading |
| Voltage at the ADC CH1-CH4 | Input register | 8-11 | 4 | Unsigned 16-bit | ÷ 1000 → V | 1650 = 1.650 V. 65535 means the channel cannot be read |
| Status CH1-CH4 | Input register | 12-15 | 4 | Unsigned 16-bit | none | 0 = OK, 1 = OPEN, 2 = SHORT, 65535 = the ADS1115 does not answer over I2C |
| Heartbeat | Input register | 16 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |

Each register is the average of `AVG_SAMPLES` conversions (default 8). Registers show "no valid reading" for all channels from power-up until the first average is ready, and again if the ADS1115 stops answering. The resolution of the temperature is limited by the ADC and the sensor: at 25 °C one ADC count is about 0.01 °C, at the cold end (−40 °C) about 0.5 °C. The accuracy of the sensor (resistance and B-value tolerance of ±1 % to ±3 %, datasheet) is larger than that, so a reading is only as accurate as the thermistor unless you calibrate with `T_OFFSET_C`.

## Troubleshooting

If the Serial Monitor says the X-T4 was not found, power down, reseat the module and check that no other module uses the same I2C address and that exactly one DIP switch is ON. If a channel shows OPEN, the thermistor is not connected, a wire is broken or the thermistor is open. If it shows SHORT, check the wires and the thermistor with a multimeter. If a low-resistance sensor reads cold and a high-resistance one reads hot, the divider is the other way round: set `THERMISTOR_HIGH_SIDE` to `false`. If all channels read the same offset, compare with a reference thermometer and correct `T_OFFSET_C`, or check `B_VALUE` and `R_NOMINAL` against your sensor. If the readings are noisy, separate the sensor wiring from AC, relay and motor wiring and use shielded cable. If a channel shows the temperature of another terminal, the channel order differs from `ADS_CH`: compare terminal and channel in test 2.6 of the checklist and change `ADS_CH`. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-T4 - JSON.json` on a real NORVI X1 + X-T4. Nothing in the T4 package has run on hardware yet, so every result below is open.

Equipment: four 10 kΩ NTC thermistors (B about 3950) or, to start with, fixed resistors of 1 kΩ, 2.2 kΩ, 4.7 kΩ, 10 kΩ, 22 kΩ and 100 kΩ (1 % or better) with a multimeter to check their real value. A reference thermometer, a glass of ice water and a glass of warm water for the sensor tests. Never apply a voltage to the inputs.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| ADS1115 address found (Serial Monitor) | |
| Thermistors / resistors / thermometer used | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-T4 (ADS1115) found at 0x.." (note the address), the IP address, and HB lines with the four channels | | |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read T4 shows green "active" | | |
| 1.3 | Modbus test tool: read 17 registers from address 0 | Values match the dashboard | | |
| 1.4 | Dashboard opens at `/dashboard/t4` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Change the DIP switches to another address (one switch ON) and restart | The sketch finds the module at the new address (Serial Monitor). Note the DIP setting and the address | | |

### 2. Inputs

Do 2.1-2.5 first, with fixed resistors across TMn+ / TMn-. They check the circuit that this package only assumes. Expected values are for `THERMISTOR_HIGH_SIDE true`, `VREF_V` 3.3 and `R_FIXED` 10 kΩ.

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected to CH1 | OPEN, no temperature, ADC voltage about 0.000 V | | ADC voltage: |
| 2.2 | Fit a 10 kΩ resistor on CH1 | About 25.0 °C (within about ±0.5 °C for a 1 % resistor), ADC voltage about 1.650 V, resistance 10.00 kΩ | | Voltage: |
| 2.3 | Fit a 1 kΩ resistor on CH1, then a 100 kΩ resistor | 1 kΩ: about 87.7 °C, 3.000 V. 100 kΩ: about −19.1 °C, 0.300 V. If it is the other way round (1 kΩ reads −19.1 °C), the divider is reversed: set `THERMISTOR_HIGH_SIDE` to `false`, re-flash and repeat | | Voltages: |
| 2.4 | Fit 2.2 kΩ, 4.7 kΩ and 22 kΩ in turn | About 63.5 °C (2.705 V), 43.0 °C (2.245 V) and 8.3 °C (1.031 V) | | Voltages: |
| 2.5 | If the voltages differ from the table by a constant ratio or the 10 kΩ reading is not 1.650 V | Note the voltages. Check `VREF_V` and `R_FIXED` against what you measured (supply of the divider; the fixed resistor), re-flash and repeat 2.2-2.4 | | Corrections: |
| 2.6 | Repeat 2.2 on CH2, CH3 and CH4, one channel at a time with the others open | Only the channel with the resistor changes, each matches its terminal pair TM1-TM4. If not, correct `ADS_CH` and note the real order here | | Real order: |
| 2.7 | Fit four different resistors at once (for example 1, 4.7, 10 and 22 kΩ) | Four different readings, each on the right channel | | |
| 2.8 | Short the two terminals of CH1 with a wire | SHORT, no temperature, ADC voltage about 3.3 V | | |
| 2.9 | Connect a real 10 kΩ NTC thermistor to CH1 at room temperature | Close to the reference thermometer (within about ±1 °C), resistance about 10 kΩ at 25 °C | | Thermometer: |
| 2.10 | Put the thermistor in ice water, then warm water | Reading follows the thermometer: about 0 °C (resistance about 33.6 kΩ) in ice water, and rises when it is warmed | | Ice: / Warm: |
| 2.11 | Compare with the multimeter: measure the thermistor resistance (disconnected) and the resistance shown in the table | The same within the tolerance of the multimeter and the ±1-3 % of the sensor | | |
| 2.12 | Disconnect the thermistor while the system runs, then reconnect it | OPEN within about 1 s, then the reading returns by itself | | |
| 2.13 | Check the history chart while warming and cooling the sensor | The line follows the readings, no gaps | | |
| 2.14 | Check the table | Temperature, resistance, ADC voltage and status are consistent with the gauges | | |
| 2.15 | If the readings are off by a constant amount | Adjust `T_OFFSET_C` for that channel (or `B_VALUE` if the error changes with temperature), re-flash and repeat 2.9-2.10 | | Corrections: |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself and the readings return | | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and the dashboard works | | |
| 3.5 | Power down and remove the X-T4, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows NO COMM for all channels | | |
| 3.6 | Power down, put the X-T4 back, power up | The sketch finds the module and the readings return | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with a steady temperature | No freezing, no errors in the Node-RED log, the reading stays within ±0.5 °C | | Duration: |
| 4.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts or "not answering" messages | | |

