# NORVI X-Q4 – 4 transistor outputs

Node-RED flow and NORVI X1 firmware for the X-Q4 (4 transistor outputs). The dashboard shows: 4 output switches, All OFF button, output state indicators, output table, online/offline indicator.

The X-Q4 is an **output** module, so this flow writes to the X1 as well as reading from it. Switching an output can start a motor, open a valve or energise a relay. Test with no load connected first.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-Q4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-Q4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Results

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard3.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor3.png" width="1000" alt="My image">

## Hardware

Seat the X-Q4 on the expansion bus of the X1 with the power off. The module needs two supplies: the X1 powers its logic through the expansion port, and the load supply goes to the **POWER** terminal block on the X-Q4 (24 V to a 24V terminal, return to a GND terminal). Wire one lead of each load to TR1-TR4 and the other lead to GND. An output that is ON sources 24 V DC at its TRx terminal, and an output that is OFF is left floating. Each output has a resettable PTC fuse, so keep every load within the module's 24 V DC rating. The X-Q4 uses IO14, IO35, IO37 and IO41 and cannot be combined with another module that uses the same pins.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), but set **PSRAM** to **QSPI PSRAM** (IO35 and IO37 cannot be used with OPI PSRAM). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The sketch switches all outputs OFF at power-up. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `OUTPUT_ON_LEVEL` | `HIGH` | GPIO level that switches an output ON. Correct for the X-Q4 |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all outputs switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `OUT_PIN` | `{14, 37, 41, 35}` | GPIO for TR1-TR4. Tested on hardware: TR2 = IO37 and TR4 = IO35, which is the reverse of the order in the user guide |

## Import and settings

Import `NORVI X-Q4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read Q4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/q4`.

| Widget | What it shows |
|---|---|
| TR1-TR4 output switches | Switch an output ON or OFF |
| All outputs OFF | Switches all four outputs OFF |
| Output indicators | One per output: green = ON (24 V at the terminal), grey = OFF (terminal floating) |
| Output status | One line with the state of TR1-TR4 |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| Q4 Table | Output, GPIO, state and terminal level |

The indicators show what the X1 is driving. The X-Q4 has no load feedback, so they do not show whether a load is connected or whether its fuse has tripped. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when an output is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while an output is ON, the output stays ON unless you enable `COMM_TIMEOUT_MS`.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 6, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 0-4.
Outputs: TR1 = IO14, TR2 = IO37, TR3 = IO41, TR4 = IO35 (tested on hardware; the user guide lists TR2 and TR4 the other way round).

The block is the same for function codes 3 and 4. Registers 0-4 can also be written.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Output state TR1-TR4 | Holding / input register | 0-3 | 4 | Unsigned 16-bit | read / write | 1 = ON (terminal sources 24 V), 0 = OFF (terminal floating). Any other value is rejected with exception 3 |
| Output bitmask | Holding / input register | 4 | 1 | Unsigned 16-bit | read / write | bit 0 = TR1 ... bit 3 = TR4. Valid values 0-15. Writing 0 switches all outputs OFF |
| Heartbeat | Holding / input register | 5 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s. Writing it gives exception 2 |

A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. The state registers show what the X1 is driving. The X-Q4 has no load feedback, so they do not show whether a load is connected or drawing current. All outputs are OFF after a power-up or reset.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all outputs switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If nothing switches, check that 24 V is on the POWER block, that the load return is on GND, and that the PTC fuse of the channel has not tripped (the LED stays off). If the wrong terminal switches, the GPIO order differs from the one in the sketch. The user guide lists TR2 = IO35 and TR4 = IO37, but on the unit tested TR2 is IO37 and TR4 is IO35, and the sketch uses the tested order. Compare switch, LED and terminal in test 2.6 of the checklist and change `OUT_PIN` if your module differs. If an output stays ON, disconnect the load and test again, as a shorted or overloaded channel can stick. If the module is not detected, power down, reseat it and check that no other module uses IO14, IO35, IO37 or IO41. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar. The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write.

## Test checklist

Test the flow `NORVI X-Q4 - JSON.json` on a real NORVI X1 + X-Q4.

Safety: the X-Q4 switches 24 V DC. Do the tests in section 2 with no load connected first (check the module LEDs and, if you can, a multimeter between each TRx terminal and GND). Connect a load only after the terminals match the switches.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints the IP address and HB lines with TR1..TR4 OFF | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read Q4 shows green "active" | | |
| 1.3 | Modbus test tool: read 6 registers from address 0 | Values match the dashboard (all 0 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/q4` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the POWER block, module power LED on | LED on | | |

### 2. Outputs (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Switch TR1 ON in the dashboard | Module LED 1 lights, TR1 terminal measures 24 V against GND, indicator TR1 turns green, table shows ON | | |
| 2.2 | Switch TR1 OFF | LED 1 off, terminal floating, indicator grey | | |
| 2.3 | Repeat for TR2 | Only output 2 (LED 2, terminal TR2) changes | | |
| 2.4 | Repeat for TR3 | Only output 3 (LED 3, terminal TR3) changes | | |
| 2.5 | Repeat for TR4 | Only output 4 (LED 4, terminal TR4) changes | | |
| 2.6 | Compare switch, LED and terminal for all four outputs | Switch n drives LED n and terminal TRn (sketch order: IO14, IO37, IO41, IO35). If not, correct `OUT_PIN` in the sketch and note it here | | |
| 2.7 | Switch all four ON | All four LEDs on, register 4 = 15 | | |
| 2.8 | Click "All outputs OFF" | All outputs OFF, the four switches move to OFF by themselves | | |
| 2.9 | Modbus tool: write 1 to holding register 2 (function code 6) | Output 3 ON, dashboard follows within ~1 s | | |
| 2.10 | Modbus tool: write 5 to holding register 4 | TR1 and TR3 ON, TR2 and TR4 OFF | | |
| 2.11 | Modbus tool: write 2 to holding register 0 | Exception 3 (illegal data value), output unchanged | | |
| 2.12 | Modbus tool: write 1,0,1,0 to registers 0-3 (function code 16) | TR1 and TR3 ON | | |
| 2.13 | Reload the dashboard page while an output is ON | Switch and indicator show the real state | | |
| 2.14 | Connect a load (for example a 24 V lamp or relay coil) to TR1 and switch it | Load energises and de-energises with the switch | | Load: |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch TR1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. TR1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, TR1 still ON | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 with TR1 ON | All outputs OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 3.4 | Restart Node-RED with TR1 ON | Flow starts, dashboard works, switch TR1 shows ON | | |
| 3.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch TR1 ON, stop Node-RED | TR1 switches OFF about 10 s after the last request | | |
| 3.6 | Unplug Ethernet from the NORVI X1, then switch an output on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours, switching outputs now and then | No freezing, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log after the run | No repeated errors or timeouts | | |

### Summary

Overall result:

Issues found and fixes made:
