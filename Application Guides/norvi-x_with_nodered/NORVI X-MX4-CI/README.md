# NORVI X-MX4-CI – 4 digital inputs, 4 transistor outputs, 4 current inputs

Node-RED flow and NORVI X1 firmware for the X-MX4-CI (4 isolated 24 V DC digital inputs, 4 high-side transistor outputs, 4 current inputs 4-20 mA / 0-20 mA). The dashboard shows: 4 input indicators, 4 output switches with an All OFF button, 4 current gauges (mA), history chart, channel table, module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch passed PC tests (47 checks) against a simulated PCA9538 and ADS1115: inputs, outputs, writes with good and bad values, a missing or reset module, a changed I2C address and the optional fail-safe. The flow's function nodes were run in Node.js (19 checks). Nothing has run on a real X-MX4-CI or in Node-RED yet. The test sketch from the NORVI GitHub repository was not available, so the sketch rests on the datasheet block diagram and on the code excerpts in the user guide. Please check these **unverified** points with sections 2 to 4 of the checklist: the PCA9538 bit of each output and input (assumed: outputs 1-4 = bits 0-3, inputs 1-4 = bits 4-7, taken from the guide's pin numbers 1-4 and 5-8), that an output is ON when its bit is 1 and an input is ON when its pin reads 0, the current scaling (taken from the guide's analog test code), and that terminals AIN1-AIN4 are ADS1115 inputs AIN0-AIN3.

The X-MX4-CI is an **output** module as well as an input module, so this flow writes to the X1 as well as reading from it. Switching an output can start a motor or open a valve. The outputs are high-side switches: each TRx terminal switches the 24 V supply to the load, and the load returns to GND. Each channel is rated 0.5 A (resettable fuse, trips at 1 A). Disconnect all power before wiring, and only qualified staff should wire field devices. Never apply more than 20 mA to a current input, and do not connect voltage signals to AIN1-AIN4.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-MX4-CI - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-MX4-CI - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |
| `flow-editor.png`, `dashboard.png` | Screenshots of the flow and the dashboard |

## Screenshots

**Flow in the Node-RED editor**

![NORVI X-MX4-CI flow in the Node-RED editor](flow-editor.png)

**Dashboard**

![NORVI X-MX4-CI dashboard](dashboard.png)

## Hardware

Seat the X-MX4-CI on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port and needs no separate supply for its logic. The module has two I2C devices on the shared bus (SDA = IO8, SCL = IO9), so it uses no other X1 pin except the expander reset IO21.

| Section | I2C device | Address and DIP switches |
|---|---|---|
| Digital inputs and transistor outputs | PCA9538 (reset = IO21) | DIP 1 and 2 OFF = 0x73, DIP 1 ON = 0x72, DIP 2 ON = 0x71, both ON = 0x70 |
| Current inputs | ADS1115, 16-bit | DIP 4 ON = 0x48, DIP 1 ON = 0x49, DIP 3 ON = 0x4A, DIP 2 ON = 0x4B (one switch ON) |

The two tables are separate: set a different address in both when more than one module of the same kind is on the bus (an X-R4 also uses 0x70-0x73, and the X-AI4, X-AV4 and X-T4 also use 0x48-0x4B). The sketch reads one PCA9538 and one ADS1115.

Terminals: IN1-IN4 and DCOM (digital inputs), TR1-TR4 and GND (outputs), AIN1-AIN4 and AGND (current inputs).

- **Digital inputs:** logic low below 5 V, high above 15 V, about 7 mA at 24 V. For a sourcing (PNP) sensor connect the signal to INx and the sensor 0 V to DCOM; for a sinking (NPN) sensor tie the sensor plus to the 24 V supply and DCOM to the same supply ground; a dry contact goes between INx and DCOM. All four inputs share DCOM, so do not mix sourcing and sinking sensors.
- **Transistor outputs:** connect the load between TRx and GND, at most 0.5 A per channel. Fit a flyback diode across relay coils and solenoids.
- **Current inputs:** signal to AINx, return to AGND. Each input has a 5 Ω shunt and an x20 amplifier, so 20 mA gives 2 V at the ADC.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware). The X-MX4-CI user guide uses these Tools settings: USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**. Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)); it also prints whether the digital and the analog section were found and at which address. The sketch switches all outputs OFF at power-up. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `PCA_ADDR` | `0x73` | PCA9538 address tried first. If it does not answer, 0x73 to 0x70 are scanned |
| `ADS_ADDR` | `0x4A` | ADS1115 address tried first (the address used by the guide's test code). If it does not answer, 0x48-0x4B are scanned |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all outputs switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `AVG_SAMPLES` | `8` | Conversions averaged per channel before the current registers update |
| `MA_PER_COUNT` | `4.096 / 3269.826` | mA per ADC count, the factor from the guide's analog test code. Close to 0.00125 mA per count (5 Ω x 20 = 0.1 V per mA, 125 µV per count) |
| `MA_GAIN` / `MA_OFFSET` | `1.0` / `0.0` | Per-channel correction: mA = reading x gain + offset |
| `DO_BIT` | `{0, 1, 2, 3}` | PCA9538 bit of outputs 1-4. **Not yet checked on hardware** |
| `DI_BIT` | `{4, 5, 6, 7}` | PCA9538 bit of inputs 1-4. **Not yet checked on hardware** |

## Import and settings

Import `NORVI X-MX4-CI - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read MX4-CI**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once. The current range settings (`MODE_4_20`, `LOW_FAULT_MA`, `HIGH_FAULT_MA`) are at the top of the **Decode MX4-CI data** function.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/mx4ci`.

| Widget | What it shows |
|---|---|
| Input indicators and Input status | IN1-IN4: green = ON (above 15 V), grey = OFF, `--` if the digital section does not answer |
| Output 1-4 switches | Switch a transistor output ON or OFF |
| All outputs OFF | Switches all four outputs OFF |
| Output status | One line with the state of TR1-TR4 |
| CH1-CH4 gauges and Current status | Current in mA (0-24 mA scale). Red zone below 3.8 mA (wire break or no signal) and above 20.5 mA (over range) |
| Current chart | History of the four currents, last 10 minutes |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| Digital section (I2C) | OK while the X1 can talk to the PCA9538, NOT RESPONDING otherwise |
| MX4-CI Table | Per channel: input state, output state, current, span in %, ADC count and status (OK, UNDER RANGE, OVER RANGE, NO COMM) |

The output states show what the X1 has commanded and read back from the PCA9538. The module has no feedback from the output stage, so they do not show that the load is really switched, or that the fuse of the channel has not tripped. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when an output is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while an output is ON, it stays ON unless you enable `COMM_TIMEOUT_MS`. If the X1 loses contact with the digital section, a write is answered with Modbus exception 4 and nothing changes; the sketch also sets the PCA9538 up again if it was reset (for example by a power dip). The analog and the digital section are independent: one can show an error while the other works.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 24, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 5-9 only.

The block is the same for function codes 3 and 4.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Digital input IN1-IN4 | Holding / input register | 0-3 | 4 | Unsigned 16-bit | read only | 1 = ON (terminal above 15 V), 0 = OFF. Read every 20 ms. 0 when the digital section does not answer (see register 23) |
| Input bitmask | Holding / input register | 4 | 1 | Unsigned 16-bit | read only | bit 0 = IN1 ... bit 3 = IN4 |
| Output state TR1-TR4 | Holding / input register | 5-8 | 4 | Unsigned 16-bit | read / write | 1 = ON (TRx switched to the 24 V supply), 0 = OFF. Any other value is rejected with exception 3 |
| Output bitmask | Holding / input register | 9 | 1 | Unsigned 16-bit | read / write | bit 0 = output 1 ... bit 3 = output 4. Valid values 0-15. Writing 0 switches all outputs OFF |
| Current CH1-CH4 | Holding / input register | 10-13 | 4 | Unsigned 16-bit | read only | ÷ 100 → mA. 2000 = 20.00 mA. Negative readings are shown as 0. 65535 means the channel cannot be read |
| Raw ADC count CH1-CH4 | Holding / input register | 14-17 | 4 | Signed 16-bit | read only | Values above 32767 are negative (value − 65536). One count = 125 µV at the ADC (±4.096 V range). 0 when the channel cannot be read |
| Analog status CH1-CH4 | Holding / input register | 18-21 | 4 | Unsigned 16-bit | read only | 0 = OK, 65535 = the ADS1115 does not answer over I2C |
| Heartbeat | Holding / input register | 22 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |
| Digital section status | Holding / input register | 23 | 1 | Unsigned 16-bit | read only | 1 = the PCA9538 answers on I2C and is set up, 0 = not answering |

Writing any register outside 5-9 gives exception 2 (illegal data address). A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the I2C write to the module fails, the answer is exception 4 (slave device failure) and the registers keep their old values. All outputs are OFF after a power-up or reset. If the PCA9538 is reset while running, the sketch sets it up again from the state registers within one poll cycle.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all outputs switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If the Serial Monitor says the digital section was not found, power down, reseat the module and check that `PCA_ADDR` matches the DIP switches (0x70-0x73). If it says the analog section was not found, check `ADS_ADDR` and the DIP switches (0x48-0x4B), and that no other module uses the same address. If outputs or inputs do not match the dashboard order, the PCA9538 bit order differs from the one in the sketch (the Q4 and X-R4 showed that a guide can differ from the real unit): compare switch, LED and terminal in tests 2.4 and 3.1 of the checklist and change `DO_BIT` or `DI_BIT`. An input that is always OFF: check that DCOM is connected to the sensor return and that the input voltage is above 15 V. An output that clicks on the LED but does not drive the load: check that the 24 V supply is present on the expansion port, the load is wired between TRx and GND and does not draw more than 0.5 A; an overloaded channel trips its resettable fuse and recovers once the fault is removed and the fuse has cooled. A current reading that is zero or fixed: check the loop wiring and polarity and that AGND is connected. If readings are off by a constant factor, adjust `MA_GAIN` / `MA_OFFSET`. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar (test 5.6 checks this). The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write. The reset line IO21 is driven by the sketch (low for 10 ms at start-up, then high); if the digital section is never found, check this first.

## Test checklist

Test the flow `NORVI X-MX4-CI - JSON.json` on a real NORVI X1 + X-MX4-CI. All results below are still open.

Safety: do all of sections 2 to 4 with **no load connected** to the outputs first. Check the module LEDs (indicators 1-4 are the inputs, 5-8 are the outputs) and, with a multimeter, the voltage between each TRx terminal and GND. Connect a load only after the outputs match the switches, and use a small load (for example a 24 V DC lamp, well below 0.5 A) for the first test.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| PCA9538 address found (Serial Monitor) | |
| ADS1115 address found (Serial Monitor) | |
| Current source / meter used | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "Digital section (PCA9538) found at 0x.." and "Analog section (ADS1115) found at 0x.." (note both addresses), the IP address, and HB lines with DO 0000 and "digital OK" | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read MX4-CI shows green "active" | | |
| 1.3 | Modbus test tool: read 24 registers from address 0 | Values match the dashboard | | |
| 1.4 | Dashboard opens at `/dashboard/mx4ci` | All widgets visible, Digital section shows OK | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Check no output switches while the X1 boots | No output LED lights at power-up or reset | | |

### 2. Digital inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected to the inputs | All four indicators grey (OFF) | | |
| 2.2 | Apply 24 V (DCOM to 0 V) to IN1 only | Module LED 1 lights, indicator IN1 turns green within ~1 s, table shows ON | | |
| 2.3 | Repeat for IN2, IN3, IN4, one at a time | Only that input changes. If the order differs, correct `DI_BIT` and note the real order here | | |
| 2.4 | Compare input LED, terminal and dashboard indicator for all four | Input n = LED n = indicator n (sketch order: PCA9538 bits 4, 5, 6, 7). Note whether you measured or only looked at LEDs | | |
| 2.5 | Apply all four at once, then remove them | All four ON, register 4 = 15, then all OFF | | |
| 2.6 | Apply less than 5 V, then more than 15 V to one input | OFF below 5 V, ON above 15 V | | Voltages: |
| 2.7 | Connect a real sensor or switch as in the user guide | The indicator follows the sensor | | Sensor: |

### 3. Transistor outputs (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch Output 1 ON in the dashboard | Output LED 5 lights, about 24 V between TR1 and GND, table shows ON | | |
| 3.2 | Switch Output 1 OFF | LED off, 0 V at TR1 | | |
| 3.3 | Repeat for Output 2, 3 and 4, one at a time | Only that output changes (LEDs 6, 7, 8; TR2, TR3, TR4). If the order differs, correct `DO_BIT` and note the real order here | | |
| 3.4 | Compare switch, LED and terminal for all four outputs, one at a time | Switch n drives LED n+4 and TRn (sketch order: PCA9538 bits 0, 1, 2, 3). Note whether you measured the terminals or only looked at the LEDs | | |
| 3.5 | Switch all four ON | All four outputs ON, register 9 = 15 | | |
| 3.6 | Click "All outputs OFF" | All outputs OFF, the four switches move to OFF by themselves | | |
| 3.7 | Modbus tool: write 1 to holding register 7 (function code 6) | Output 3 ON, dashboard follows within ~1 s | | |
| 3.8 | Modbus tool: write 5 to holding register 9 | Outputs 1 and 3 ON, 2 and 4 OFF | | |
| 3.9 | Modbus tool: write 2 to holding register 5 | Exception 3 (illegal data value), output unchanged | | |
| 3.10 | Modbus tool: write 1,0,1,0 to registers 5-8 (function code 16) | Outputs 1 and 3 ON | | |
| 3.11 | Modbus tool: write to register 0, 4, 10 or 23 | Exception 2 (illegal data address) | | |
| 3.12 | Reload the dashboard page while an output is ON | Switch shows the real state | | |
| 3.13 | Connect a small low-voltage load (for example a 24 V DC lamp, below 0.5 A) to output 1 and switch it | Load energises and de-energises with the switch | | Load: |

### 4. Current inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Nothing connected to CH1 | CH1 shows about 0 mA and UNDER RANGE (4-20 mA mode) | | |
| 4.2 | Apply 4 mA to CH1 | 4.00 mA within about ±0.05 mA, status OK | | |
| 4.3 | Apply 12 mA to CH1 | 12.00 mA within about ±0.05 mA | | |
| 4.4 | Apply 20 mA to CH1 | 20.00 mA within about ±0.05 mA, status OK | | |
| 4.5 | If the readings are off by a constant factor or offset | Note the readings. Adjust `MA_GAIN` / `MA_OFFSET` (and check `MA_PER_COUNT`), re-flash and repeat 4.2-4.4 | | |
| 4.6 | Repeat 4.2-4.4 on CH2, CH3 and CH4, one channel at a time with the others open | Only the channel with the signal changes, each matches its terminal AIN1-AIN4. If not, correct `ADS_CH` and note the real order here | | |
| 4.7 | Apply all four at once (for example 4, 8, 12, 16 mA) | Four different readings, each on the right channel | | |
| 4.8 | Apply 22 mA (not more) to one channel | The reading rises above 20.5 mA and the status shows OVER RANGE. If it stops below 20.5 mA, the amplifier clips: note the highest reading | | Highest reading: |
| 4.9 | Apply 3 mA to one channel | Status UNDER RANGE | | |
| 4.10 | Set `MODE_4_20` to `false` in Decode MX4-CI data, Deploy, apply 0 mA | 0.00 mA shows as OK (not UNDER RANGE). Set it back afterwards | | |
| 4.11 | Check the gauges, history chart and table while changing the signal | Gauges and chart follow the readings, the table shows input, output, current and status for each channel | | |

### 5. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 5.1 | Switch Output 1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. Output 1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 5.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, output 1 still ON | | Recovery time: |
| 5.3 | Power-cycle the NORVI X1 with output 1 ON | All outputs OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 5.4 | Restart Node-RED with output 1 ON | Flow starts, dashboard works, switch 1 shows ON | | |
| 5.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch output 1 ON, stop Node-RED | Output 1 switches OFF about 10 s after the last request | | |
| 5.6 | Unplug Ethernet from the NORVI X1, then switch an output on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |
| 5.7 | Power down, change the DIP switches of the digital section (for example DIP 2 ON = 0x71) and of the analog section (for example DIP 3 ON = 0x4A), power up | The sketch finds both sections at the new addresses (Serial Monitor). Note the DIP settings and addresses | | |
| 5.8 | Power down and remove the module, power up the X1 without it | Serial Monitor says NOT FOUND for both sections, analog channels show NO COMM, digital section NOT RESPONDING. Put the module back with the power off and power up: everything returns | | |

### 6. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 6.1 | Run for at least 3 hours with a steady current signal, switching outputs now and then | No freezing, no errors in the Node-RED log, the reading stays within the accuracy of 4.2-4.4, the digital section stays OK | | Duration: |
| 6.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts, "not answering" or "setup lost" messages | | |

### Summary

Overall result:

Issues found and fixes made:
