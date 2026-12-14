# NORVI X-Q16 – 16 transistor outputs

Node-RED flow and NORVI X1 firmware for the X-Q16 (16 high-side transistor outputs, 24 V DC, 0.5 A per channel). The dashboard shows: 16 output switches, All OFF button, output state indicators, output table, X-Q16 module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch compiled on a PC and passed 50 checks against a simulated PCA9555 and a simulated Modbus client (including the output order, and a check that no output is ever driven ON while the module starts up), and the flow's function nodes were run in Node.js (13 checks). Nothing has run on a real X-Q16 or in Node-RED with the real module yet. The flow and the Modbus block follow the X-Q8 package, because the X-Q16 is driven the same way, only through a 16-bit PCA9555 expander instead of an 8-bit PCA9538. Please check these **unverified** points with section 2 of the checklist: which expander bit drives which terminal (the sketch uses TR1-TR8 = port 0 bits 0-7 and TR9-TR16 = port 1 bits 15 down to 8, reversed inside port 1; neither NORVI document gives the order), and that an output ON really means the expander bit is HIGH.

The X-Q16 is an **output** module, so this flow writes to the X1 as well as reading from it. Switching an output can start a motor, open a valve or energise a relay. Test with no load connected first.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-Q16 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `flow-editor.png` | Screenshot of the flow in the Node-RED editor |
| `dashboard.png` | Screenshot of the dashboard |
| `NORVI X-Q16 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor q16.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard q16.png" width="1000" alt="My image">

## Hardware

Seat the X-Q16 on the expansion bus of the X1 with the power off. The module needs two supplies: the X1 powers its logic through the expansion port, and the load supply goes to the **POWER** terminal block on the X-Q16 (24 V to one of the two 24V terminals, return to a GND terminal). Wire one lead of each load to TR1-TR16 and the other lead to GND (the output block has two GND terminals, 17 and 18). An output that is ON sources 24 V DC at its TRx terminal, and an output that is OFF is left floating (high impedance). Each output is optically isolated, uses a P-channel MOSFET high-side switch and has a resettable PTC fuse. Keep every load within **0.5 A per channel** and 24 V DC, and the total within the **8 A** supply rating of the module. For inductive loads (relay coils, solenoids) stay inside the fuse and switching limits.

The X-Q16 is switched over I2C (SDA = IO8, SCL = IO9) and does not use any other GPIO of the X1.

## I2C address

| Source | What it says |
|---|---|
| Datasheet block diagram and user guide register map | A **PCA9555** (16-bit expander) drives the sixteen channels |
| User guide and datasheet DIP table | DIP 1-3 select `0x27` (all OFF), `0x26`, `0x25`, `0x24`, `0x23`, `0x22`, `0x21` and `0x20` (all ON). DIP 4 is not used. Both documents agree |
| User guide troubleshooting table and expansion-port table | Mention a PCA9539 at `0x75`. Those pins (CS1-CS4, P1_1...) belong to the CPU side of the expansion port, so `0x75` is taken to be the X1's own expander, **not** the X-Q16 |

The sketch talks only to `Q16_ADDR` (default `0x27`) and never to `0x75`. Unlike some other packages it does **not** scan a range of addresses: `0x20-0x27` is also used by other I2C expanders, and writing to the wrong module could switch its outputs. If you change the DIP switches, change `Q16_ADDR` to match. If another module on the same bus uses the same address, give the two modules different DIP addresses. The Serial Monitor prints whether the module was found at `Q16_ADDR`.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-Q16 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). No extra library is needed: the sketch talks to the PCA9555 directly. The sketch contains a small `ModbusServer` wrapper class. It is needed because Ethernet library 2.0.2 does not implement `begin(uint16_t)`, which the ESP32 core 2.0.x declares as pure virtual; without the wrapper the compiler stops with an "abstract type" error, so no library patch is needed. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `Q16_ADDR` | `0x27` | I2C address of the X-Q16 (DIP 1-3). Only this address is used |
| `OUTPUT_ON_LEVEL` | `1` | Expander bit value that switches an output ON (HIGH, as in the user guide: "High turns on, Low turns off") |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all outputs switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `OUT_BIT` | `{0, 1, 2, 3, 4, 5, 6, 7, 15, 14, 13, 12, 11, 10, 9, 8}` | Expander bit for TR1-TR16: TR1-TR8 = port 0 bits 0-7, TR9-TR16 = port 1 bits 15 down to 8 (reversed inside port 1). Neither NORVI document gives the order: if a wrong terminal switches, change it |

**Start-up safety.** The PCA9555 powers up with all pins as inputs and all output bits HIGH. Making the pins outputs while the output register still holds that value would switch **all 16 outputs ON** for a moment. The sketch therefore writes the output register (all OFF) first and only then makes the pins outputs, and it does the same whenever it has to set the module up again. All outputs are OFF after a power-up or reset of the X1.

The Serial Monitor prints `HB n | TR1-16 0000000000000000 | X-Q16 OK` once per second (one digit per output, TR1 first, `1` = ON).

## Import and settings

Import `NORVI X-Q16 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read Q16**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/q16`.

| Widget | What it shows |
|---|---|
| TR1-TR16 output switches | Switch an output ON or OFF |
| All outputs OFF | Switches all sixteen outputs OFF |
| Output indicators | One per output: green = ON (24 V at the terminal), grey = OFF (terminal floating) |
| Output status | One line with the state of TR1-TR16 |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-Q16 module (I2C) | OK while the PCA9555 answers on I2C, NOT RESPONDING if it does not (module missing, wrong address, bus fault) |
| Q16 Table | Output, PCA9555 bit, state and terminal level |

The indicators show what the X1 has commanded and read back from the PCA9555. The X-Q16 has no load feedback, so they do not show whether a load is connected, whether 24 V is present on the POWER block or whether a PTC fuse has tripped. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when an output is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while an output is ON, the output stays ON unless you enable `COMM_TIMEOUT_MS`.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 19, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 0-16.

The block is the same for function codes 3 and 4. Registers 0-16 can also be written.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Output state TR1-TR16 | Holding / input register | 0-15 | 16 | Unsigned 16-bit | read / write | 1 = ON (terminal sources 24 V), 0 = OFF (terminal floating). Any other value is rejected with exception 3 |
| Output bitmask | Holding / input register | 16 | 1 | Unsigned 16-bit | read / write | bit 0 = TR1 ... bit 15 = TR16. Valid values 0-65535. Writing 0 switches all outputs OFF, 65535 switches all ON |
| Heartbeat | Holding / input register | 17 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s. Writing it gives exception 2 |
| X-Q16 module status | Holding / input register | 18 | 1 | Unsigned 16-bit | read only | 1 = the PCA9555 answers on I2C and holds the expected setup, 0 = not answering. Writing it gives exception 2 |

A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the module does not accept a write on I2C, the X1 answers with exception 4 and the registers keep their old values. If the PCA9555 loses its setup (for example after a power dip) the sketch sets it up again within one second and restores the commanded outputs.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all outputs switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If the Serial Monitor says the X-Q16 was not found, power down, reseat the module and check the DIP switches (DIP 1-3 only), that no other module uses the same I2C address, and `Q16_ADDR`. If the dashboard shows the module as NOT RESPONDING while the Connection is ONLINE, the X1 cannot talk to the module over I2C. If nothing switches, check that 24 V is on the POWER block, that the load return is on GND, and that the PTC fuse of the channel has not tripped (the LED stays off). If the wrong terminal switches, the bit order differs from the one in the sketch: compare switch, LED and terminal in test 2.17 of the checklist and change `OUT_BIT`. If every output behaves inverted, change `OUTPUT_ON_LEVEL`. If an output stays ON, disconnect the load and test again, as a shorted or overloaded channel can stick; power-cycle to reset the PTC. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar. The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-Q16 - JSON.json` on a real NORVI X1 + X-Q16. Nothing in the Q16 package has run on hardware yet, so every result below is open.

Safety: the X-Q16 switches 24 V DC. Do the tests in section 2 with no load connected first (check the module LEDs and, if you can, a multimeter between each TRx terminal and GND). Connect a load only after the terminals match the switches. Never exceed 0.5 A per channel or 8 A in total.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-Q16 I2C address found (Serial Monitor) | |
| DIP switch setting | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-Q16 at I2C 0x27: found", the IP address, and HB lines with sixteen 0 and X-Q16 OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read Q16 shows green "active" | | |
| 1.3 | Modbus test tool: read 19 registers from address 0 | Values match the dashboard (outputs 0, register 18 = 1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/q16` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the POWER block, module power LED on | LED on | | |
| 1.7 | Power-up with the module seated: watch all 16 LEDs while the X1 boots | No output LED lights at any time during boot | | |
| 1.8 | Change DIP 1-3 to another address, set `Q16_ADDR` to match and restart | The sketch finds the module at the new address. Note the DIP setting and the address | | |

### 2. Outputs (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Switch TR1 ON in the dashboard | Module LED 1 lights, TR1 terminal measures 24 V against GND, indicator TR1 turns green, table shows ON | | |
| 2.2 | Switch TR1 OFF | LED 1 off, terminal floating, indicator grey | | |
| 2.3 | Switch TR2 ON, then OFF | Only output 2 (LED 2, terminal TR2) changes | | |
| 2.4 | Switch TR3 ON, then OFF | Only output 3 (LED 3, terminal TR3) changes | | |
| 2.5 | Switch TR4 ON, then OFF | Only output 4 (LED 4, terminal TR4) changes | | |
| 2.6 | Switch TR5 ON, then OFF | Only output 5 (LED 5, terminal TR5) changes | | |
| 2.7 | Switch TR6 ON, then OFF | Only output 6 (LED 6, terminal TR6) changes | | |
| 2.8 | Switch TR7 ON, then OFF | Only output 7 (LED 7, terminal TR7) changes | | |
| 2.9 | Switch TR8 ON, then OFF | Only output 8 (LED 8, terminal TR8) changes | | |
| 2.10 | Switch TR9 ON, then OFF | Only output 9 (LED 9, terminal TR9) changes. With the current `OUT_BIT` this is expander bit 15 (the last bit of port 1) | | |
| 2.11 | Switch TR10 ON, then OFF | Only output 10 changes | | |
| 2.12 | Switch TR11 ON, then OFF | Only output 11 changes | | |
| 2.13 | Switch TR12 ON, then OFF | Only output 12 changes | | |
| 2.14 | Switch TR13 ON, then OFF | Only output 13 changes | | |
| 2.15 | Switch TR14 ON, then OFF | Only output 14 changes | | |
| 2.16 | Switch TR15 ON, then OFF | Only output 15 changes | | |
| 2.17 | Switch TR16 ON, then OFF. Then compare switch, LED and terminal for all sixteen outputs | Switch n drives LED n and terminal TRn. If not, correct `OUT_BIT` in the sketch and note the real order here | | Real order: |
| 2.18 | Switch all sixteen ON | All sixteen LEDs on, register 16 = 65535 | | |
| 2.19 | Click "All outputs OFF" | All outputs OFF, the sixteen switches move to OFF by themselves | | |
| 2.20 | Modbus tool: write 1 to holding register 2 (function code 6) | Output 3 ON, dashboard follows within ~1 s | | |
| 2.21 | Modbus tool: write 5 to holding register 16 | TR1 and TR3 ON, all others OFF | | |
| 2.22 | Modbus tool: write 32768 to holding register 16 | Only TR16 ON | | |
| 2.23 | Modbus tool: write 2 to holding register 0 | Exception 3 (illegal data value), output unchanged | | |
| 2.24 | Modbus tool: write 1,0,1,0,1,0,1,0,0,0,0,0,0,0,0,1 to registers 0-15 (function code 16) | TR1, TR3, TR5, TR7 and TR16 ON | | |
| 2.25 | Reload the dashboard page while an output is ON | Switch and indicator show the real state | | |
| 2.26 | Connect a load (for example a 24 V lamp or relay coil, well under 0.5 A) to TR1 and switch it | Load energises and de-energises with the switch | | Load: |
| 2.27 | Optional: connect loads to several outputs at once | All switch correctly, the module stays within its 8 A total | | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch TR1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. TR1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, TR1 still ON | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 with TR1 ON | All outputs OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 3.4 | Restart Node-RED with TR1 ON | Flow starts, dashboard works, switch TR1 shows ON | | |
| 3.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch TR1 ON, stop Node-RED | TR1 switches OFF about 10 s after the last request | | |
| 3.6 | Unplug Ethernet from the NORVI X1, then switch an output on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |
| 3.7 | Power down and remove the X-Q16, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows X-Q16 module NOT RESPONDING, writes answer with exception 4 | | |
| 3.8 | Power down, put the X-Q16 back, power up | The sketch finds the module and the outputs work again | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours, switching outputs now and then | No freezing, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log and the Serial Monitor after the run | No repeated errors, timeouts or "NOT RESPONDING" messages | | |

### Summary

Overall result:

Issues found and fixes made:
