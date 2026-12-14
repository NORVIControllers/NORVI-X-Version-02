# NORVI X-Q8 – 8 transistor outputs

Node-RED flow and NORVI X1 firmware for the X-Q8 (8 high-side transistor outputs, 24 V DC, 0.5 A per channel). The dashboard shows: 8 output switches, All OFF button, output state indicators, output table, X-Q8 module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch was syntax-checked on a PC and the flow was checked for broken links, but nothing has run on a real X-Q8 or in Node-RED yet. The flow and the Modbus block follow the X-R4 package, which is tested, because the X-Q8 is driven the same way (PCA9538 I2C expander). Please check these **unverified** points with section 2 of the checklist: the I2C address (the documents disagree, see below), and which PCA9538 bit drives which terminal (TR1-TR8 are assumed to be bits IO0-IO7).

The X-Q8 is an **output** module, so this flow writes to the X1 as well as reading from it. Switching an output can start a motor, open a valve or energise a relay. Test with no load connected first.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-Q8 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `flow-editor.png` | Screenshot of the flow in the Node-RED editor |
| `dashboard.png` | Screenshot of the dashboard |
| `NORVI X-Q8 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor q8.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard q8.png" width="1000" alt="My image">

## Hardware

Seat the X-Q8 on the expansion bus of the X1 with the power off. The module needs two supplies: the X1 powers its logic through the expansion port, and the load supply goes to the **POWER** terminal block on the X-Q8 (24 V to one of the two 24V terminals, return to a GND terminal). Wire one lead of each load to TR1-TR8 and the other lead to GND (terminal 9 of the output block). An output that is ON sources 24 V DC at its TRx terminal, and an output that is OFF is left floating (high impedance). Each output is optically isolated, uses a P-channel MOSFET high-side switch and has a resettable PTC fuse. Keep every load within **0.5 A per channel** and 24 V DC, and the total within the 4-5 A supply rating of the module. For inductive loads (relay coils, solenoids) stay inside the fuse and switching limits.

The X-Q8 is switched over I2C (SDA = IO8, SCL = IO9, reset = IO21) and does not use any other GPIO of the X1.

## I2C address

The user guide and the datasheet are not consistent on the address, so the sketch does not rely on one value:

| Source | What it says |
|---|---|
| Datasheet block diagram, user guide test sketch | A **PCA9538** drives the eight channels, test sketch address `0x73` |
| User guide DIP table | DIP 1 / DIP 2 select `0x73` (both OFF), `0x72` (DIP 1 ON), `0x71` (DIP 2 ON), `0x70` (both ON). DIP 3 and 4 are not used |
| User guide text and expansion-port table | Mention a PCA9539 at `0x75`. Those pins (CS1-CS4, P1_1...) belong to the CPU side of the expansion port, so `0x75` is taken to be the X1's own expander, **not** the X-Q8 |

The sketch tries `Q8_ADDR` (default `0x73`) first and then scans `0x70`-`0x73`. It never writes to `0x75`. The Serial Monitor prints the address it found. If an X-R4 (also a PCA9538 at `0x70`-`0x73`) is on the same bus, give the two modules different DIP addresses, and set `Q8_ADDR` so the sketch drives the right one.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-Q8 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). No extra library is needed: the sketch talks to the PCA9538 directly. The sketch switches all outputs OFF at power-up. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `Q8_ADDR` | `0x73` | I2C address tried first. 0x70-0x73 are scanned if it does not answer |
| `OUTPUT_ON_LEVEL` | `1` | PCA9538 bit value that switches an output ON (HIGH, as in the user guide's example sketch) |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all outputs switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `OUT_BIT` | `{0, 1, 2, 3, 4, 5, 6, 7}` | PCA9538 bit (IO0-IO7) for TR1-TR8. From the block diagram and by analogy with the X-R4, not yet checked on hardware |

The Serial Monitor prints `HB n | TR1 OFF | ... | TR8 OFF | X-Q8 OK` once per second.

## Import and settings

Import `NORVI X-Q8 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read Q8**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/q8`.

| Widget | What it shows |
|---|---|
| TR1-TR8 output switches | Switch an output ON or OFF |
| All outputs OFF | Switches all eight outputs OFF |
| Output indicators | One per output: green = ON (24 V at the terminal), grey = OFF (terminal floating) |
| Output status | One line with the state of TR1-TR8 |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-Q8 module (I2C) | OK while the PCA9538 answers on I2C, NOT RESPONDING if it does not (module missing, wrong address, bus fault) |
| Q8 Table | Output, PCA9538 bit, state and terminal level |

The indicators show what the X1 has commanded and read back from the PCA9538. The X-Q8 has no load feedback, so they do not show whether a load is connected, whether 24 V is present on the POWER block or whether a PTC fuse has tripped. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when an output is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while an output is ON, the output stays ON unless you enable `COMM_TIMEOUT_MS`.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 11, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 0-8.

The block is the same for function codes 3 and 4. Registers 0-8 can also be written.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Output state TR1-TR8 | Holding / input register | 0-7 | 8 | Unsigned 16-bit | read / write | 1 = ON (terminal sources 24 V), 0 = OFF (terminal floating). Any other value is rejected with exception 3 |
| Output bitmask | Holding / input register | 8 | 1 | Unsigned 16-bit | read / write | bit 0 = TR1 ... bit 7 = TR8. Valid values 0-255. Writing 0 switches all outputs OFF |
| Heartbeat | Holding / input register | 9 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s. Writing it gives exception 2 |
| X-Q8 module status | Holding / input register | 10 | 1 | Unsigned 16-bit | read only | 1 = the PCA9538 answers on I2C and holds the expected setup, 0 = not answering. Writing it gives exception 2 |

A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the module does not accept a write on I2C, the X1 answers with exception 4 and the registers keep their old values. If the PCA9538 loses its setup (for example after a power dip) the sketch sets it up again within one second. All outputs are OFF after a power-up or reset.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all outputs switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If the Serial Monitor says the X-Q8 was not found, power down, reseat the module and check the DIP switches (user guide: DIP 1 and 2 only), that no other module uses the same I2C address, and `Q8_ADDR`. If the dashboard shows the module as NOT RESPONDING while the Connection is ONLINE, the X1 cannot talk to the module over I2C. If nothing switches, check that 24 V is on the POWER block, that the load return is on GND, and that the PTC fuse of the channel has not tripped (the LED stays off). If the wrong terminal switches, the bit order differs from the one in the sketch: compare switch, LED and terminal in test 2.10 of the checklist and change `OUT_BIT`. If every output behaves inverted, change `OUTPUT_ON_LEVEL`. If an output stays ON, disconnect the load and test again, as a shorted or overloaded channel can stick; power-cycle to reset the PTC. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar. The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-Q8 - JSON.json` on a real NORVI X1 + X-Q8. Nothing in the Q8 package has run on hardware yet, so every result below is open.

Safety: the X-Q8 switches 24 V DC. Do the tests in section 2 with no load connected first (check the module LEDs and, if you can, a multimeter between each TRx terminal and GND). Connect a load only after the terminals match the switches. Never exceed 0.5 A per channel.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-Q8 I2C address found (Serial Monitor) | |
| DIP switch setting | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-Q8 at I2C 0x..: found" (note the address), the IP address, and HB lines with TR1..TR8 OFF and X-Q8 OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read Q8 shows green "active" | | |
| 1.3 | Modbus test tool: read 11 registers from address 0 | Values match the dashboard (outputs 0, register 10 = 1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/q8` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the POWER block, module power LED on | LED on | | |
| 1.7 | Change DIP 1 / DIP 2 to another address and restart | The sketch finds the module at the new address (Serial Monitor). Note the DIP setting and the address | | |

### 2. Outputs (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Switch TR1 ON in the dashboard | Module LED 1 lights, TR1 terminal measures 24 V against GND, indicator TR1 turns green, table shows ON | | |
| 2.2 | Switch TR1 OFF | LED 1 off, terminal floating, indicator grey | | |
| 2.3 | Repeat for TR2 | Only output 2 (LED 2, terminal TR2) changes | | |
| 2.4 | Repeat for TR3 | Only output 3 (LED 3, terminal TR3) changes | | |
| 2.5 | Repeat for TR4 | Only output 4 (LED 4, terminal TR4) changes | | |
| 2.6 | Repeat for TR5 | Only output 5 (LED 5, terminal TR5) changes | | |
| 2.7 | Repeat for TR6 | Only output 6 (LED 6, terminal TR6) changes | | |
| 2.8 | Repeat for TR7 | Only output 7 (LED 7, terminal TR7) changes | | |
| 2.9 | Repeat for TR8 | Only output 8 (LED 8, terminal TR8) changes | | |
| 2.10 | Compare switch, LED and terminal for all eight outputs | Switch n drives LED n and terminal TRn. If not, correct `OUT_BIT` in the sketch and note the real order here | | Real order: |
| 2.11 | Switch all eight ON | All eight LEDs on, register 8 = 255 | | |
| 2.12 | Click "All outputs OFF" | All outputs OFF, the eight switches move to OFF by themselves | | |
| 2.13 | Modbus tool: write 1 to holding register 2 (function code 6) | Output 3 ON, dashboard follows within ~1 s | | |
| 2.14 | Modbus tool: write 5 to holding register 8 | TR1 and TR3 ON, all others OFF | | |
| 2.15 | Modbus tool: write 256 to holding register 8 | Exception 3 (illegal data value), outputs unchanged | | |
| 2.16 | Modbus tool: write 2 to holding register 0 | Exception 3 (illegal data value), output unchanged | | |
| 2.17 | Modbus tool: write 1,0,1,0,1,0,1,0 to registers 0-7 (function code 16) | TR1, TR3, TR5 and TR7 ON | | |
| 2.18 | Reload the dashboard page while an output is ON | Switch and indicator show the real state | | |
| 2.19 | Connect a load (for example a 24 V lamp or relay coil, well under 0.5 A) to TR1 and switch it | Load energises and de-energises with the switch | | Load: |
| 2.20 | Optional: connect loads to several outputs at once | All switch correctly, the module stays within its 4-5 A total | | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch TR1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. TR1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, TR1 still ON | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 with TR1 ON | All outputs OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 3.4 | Restart Node-RED with TR1 ON | Flow starts, dashboard works, switch TR1 shows ON | | |
| 3.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch TR1 ON, stop Node-RED | TR1 switches OFF about 10 s after the last request | | |
| 3.6 | Unplug Ethernet from the NORVI X1, then switch an output on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |
| 3.7 | Power down and remove the X-Q8, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows X-Q8 module NOT RESPONDING, writes answer with exception 4 | | |
| 3.8 | Power down, put the X-Q8 back, power up | The sketch finds the module and the outputs work again | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours, switching outputs now and then | No freezing, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log and the Serial Monitor after the run | No repeated errors, timeouts or "NOT RESPONDING" messages | | |


