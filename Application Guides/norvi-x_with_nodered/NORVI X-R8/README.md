# NORVI X-R8 – 8 relay outputs

Node-RED flow and NORVI X1 firmware for the X-R8 (8 single-pole normally open relays, each with its own COM and NO terminal, 5 A, 250 V AC / 30 V DC). The dashboard shows: 8 relay switches, All OFF button, relay state indicators, relay table, X-R8 module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch was syntax-checked on a PC and the flow's function nodes were run in Node.js with sample data. Nothing has run on a real X-R8 or in Node-RED with the real module yet. The package follows the X-R4 package, which **is** tested on hardware (relays 1-4, PCA9538 bits 0-3, relay ON = bit HIGH), and the X-Q8 package (8 channels on the same expander). The one point to check is that relays **5-8** are on PCA9538 bits 4-7, see section 2 of the checklist. The user guide's test sketch numbers the relays 1..8 through a library whose bit numbering is not documented.

The X-R8 is an **output** module, so this flow writes to the X1 as well as reading from it. Switching a relay can start a motor, open a valve or switch mains voltage. Test with no load connected first.

> **WARNING – mains voltage.** The relay contacts can switch up to 250 V AC. Disconnect and verify all power sources before installing, wiring or servicing the module. Install and wire it only if you are a qualified electrician. Never exceed the rated switching voltage (250 V AC / 30 V DC) or current (5 A) on any channel.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-R8 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `flow-editor.png` | Screenshot of the flow in the Node-RED editor |
| `dashboard.png` | Screenshot of the dashboard |
| `NORVI X-R8 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor r8.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard r8.png" width="1000" alt="My image">

## Hardware

Seat the X-R8 on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port (80 mA) and needs no separate supply for its logic, provided the X1 runs from a regulated 24 V DC supply rated at least 1 A. Each channel is a single-pole, normally open contact with a **COM** and a **NO** terminal (NO1/COM1 to NO8/COM8; the datasheet calls them RO1_NO / RO1_COM ... RO8_NO / RO8_COM). Connect one side of the field supply to COM, and the load between NO and the return of the field supply. The relay only closes when the firmware switches the channel on. The relays are controlled through a PCA9538 over I2C (SDA = IO8, SCL = IO9, reset = IO21), so the module does not use any other X1 pin.

| Contact rating | Value |
|---|---|
| Rated switching voltage | 250 V AC / 30 V DC (maximum 277 V AC) |
| Rated and limiting continuous current | 5 A per channel |
| Breaking capacity | 1250 VA (AC) / 750 W (DC) |
| Isolation between open contacts | 750 Vrms |
| Initial contact resistance | 30 mΩ or less (5 V DC, 100 mA) |
| Mechanical endurance | 10 x 10⁶ operations |

Keep AC and DC wiring separate and labelled, and check that the total load current also fits your enclosure and supply design, not only the per-channel rating. Inductive loads (contactor coils, solenoids, motors) wear the contacts faster and can need a suppressor; stay within the breaking capacity above. A load that is the coil of a larger contactor is the usual way to switch heavy loads.

## I2C address

| DIP 1 | DIP 2 | DIP 3 | DIP 4 | Address |
|---|---|---|---|---|
| OFF | OFF | x | x | 0x73 (default) |
| ON | OFF | x | x | 0x72 |
| OFF | ON | x | x | 0x71 |
| ON | ON | x | x | 0x70 |

DIP 3 and 4 are not used. The user guide and the datasheet agree on this table. The pin tables also mention a PCA9539 at `0x75`: those pins (CS1-CS4, P1_1...) belong to the CPU side of the expansion port, so `0x75` is taken to be the X1's own expander, **not** the X-R8. The sketch talks only to `R8_ADDR` (default `0x73`) and never to `0x75`. It does **not** scan `0x70`-`0x73`, because an X-Q8, X-R4 or X-DA8 on the same bus uses the same expander family and range, and writing to the wrong module could switch its outputs. If you change the DIP switches, change `R8_ADDR` to match, and give two modules on the same bus different addresses. The datasheet lists "Direct GPIO / Internal Expansion Bus" as the communication bus in one table; the user guide and the block diagram show I2C through a PCA9538, which is what the sketch uses.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-R8 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)); it also prints whether the X-R8 was found at its I2C address. No extra library is needed: the sketch talks to the PCA9538 directly. The sketch contains the same small `ModbusServer` wrapper as the X-Q16 sketch, needed because Ethernet library 2.0.2 does not implement `begin(uint16_t)`, which the ESP32 core 2.0.x declares as pure virtual. The sketch switches all relays OFF at power-up. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `R8_ADDR` | `0x73` | I2C address of the X-R8. Must match the DIP switches. Only this address is used |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all relays switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `RELAY_BIT` | `{0, 1, 2, 3, 4, 5, 6, 7}` | PCA9538 output bit for relays 1-8. Relays 1-4 are confirmed on the X-R4, relays 5-8 are not yet checked on the X-R8 |

The Serial Monitor prints `HB n | R1 OFF | ... | R8 OFF | X-R8 OK` once per second.

## Import and settings

Import `NORVI X-R8 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read R8**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/r8`.

| Widget | What it shows |
|---|---|
| Relay 1-8 switches | Switch a relay ON or OFF |
| All relays OFF | Switches all eight relays OFF |
| Relay indicators | One per relay: green = ON (COM-NO closed), grey = OFF (contact open) |
| Relay status | One line with the state of relays 1-8 |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-R8 module (I2C) | OK while the PCA9538 answers on I2C, NOT RESPONDING if it does not |
| R8 Table | Relay, PCA9538 bit, state and contact |

The indicators show what the X1 has commanded and read back from the PCA9538. The X-R8 has no contact feedback, so they do not show whether the contact is really closed or whether a load is connected. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when a relay is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while a relay is ON, the relay stays ON unless you enable `COMM_TIMEOUT_MS`.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 11, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 0-8.

The block is the same for function codes 3 and 4. Registers 0-8 can also be written.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Relay state 1-8 | Holding / input register | 0-7 | 8 | Unsigned 16-bit | read / write | 1 = ON (COM-NO closed), 0 = OFF (contact open). Any other value is rejected with exception 3 |
| Relay bitmask | Holding / input register | 8 | 1 | Unsigned 16-bit | read / write | bit 0 = relay 1 ... bit 7 = relay 8. Valid values 0-255. Writing 0 switches all relays OFF |
| Heartbeat | Holding / input register | 9 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s. Writing it gives exception 2 |
| X-R8 module status | Holding / input register | 10 | 1 | Unsigned 16-bit | read only | 1 = the PCA9538 answers on I2C and holds the expected setup, 0 = not answering. Writing it gives exception 2 |

A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the module does not accept a write on I2C, the X1 answers with exception 4 and the registers keep their old values. If the PCA9538 loses its setup (for example after a power dip) or the module is plugged in late, the sketch sets it up again within one second. All relays are OFF after a power-up or reset.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all relays switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If the Serial Monitor says the X-R8 was not found, power down, reseat the module and check the DIP switches (DIP 1 and 2 only), that no other module uses the same I2C address, that the X1 has enough supply current, and `R8_ADDR`. If the dashboard shows the module as NOT RESPONDING while the Connection is ONLINE, the X1 cannot talk to the module over I2C. If a relay clicks but the load does not switch, check the load against the ratings and that the load is wired through COM **and** NO. If the wrong relay switches, the bit order differs from the one in the sketch: compare switch, LED and contact in test 2.10 of the checklist and change `RELAY_BIT`. If a relay chatters or does not hold, check the expansion bus connector and the 24 V supply headroom. If the system resets when relays switch, check the supply rating of the X1, especially with several modules attached. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-R8 - JSON.json` on a real NORVI X1 + X-R8. Nothing in the R8 package has run on hardware yet, so every result below is open.

Safety: the relay contacts can switch mains voltage. Do the tests in section 2 with no load connected first (listen for the click, check the module LEDs and, if you can, measure continuity between COMx and NOx). Connect a load only after the relays match the switches, de-energise the circuit before every change of wiring, and never exceed 5 A, 250 V AC or 30 V DC per channel.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-R8 I2C address (DIP setting) | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-R8 at I2C 0x73: found", the IP address, and HB lines with R1..R8 OFF and X-R8 OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read R8 shows green "active" | | |
| 1.3 | Modbus test tool: read 11 registers from address 0 | Values match the dashboard (relays 0, register 10 = 1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/r8` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | Change DIP 1 / DIP 2 to another address, set `R8_ADDR`, flash | Serial Monitor shows the module found at the new address | | DIP: |

### 2. Relays (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Switch relay 1 ON in the dashboard | Relay clicks, module LED 1 lights, COM1-NO1 closes, indicator 1 turns green, table shows ON / closed | | |
| 2.2 | Switch relay 1 OFF | Relay releases, LED 1 off, contact opens, indicator grey | | |
| 2.3 | Repeat for relay 2 | Only relay 2 (LED 2, COM2-NO2) changes | | |
| 2.4 | Repeat for relay 3 | Only relay 3 changes | | |
| 2.5 | Repeat for relay 4 | Only relay 4 changes | | |
| 2.6 | Repeat for relay 5 | Only relay 5 (LED 5, COM5-NO5) changes | | |
| 2.7 | Repeat for relay 6 | Only relay 6 changes | | |
| 2.8 | Repeat for relay 7 | Only relay 7 changes | | |
| 2.9 | Repeat for relay 8 | Only relay 8 changes | | |
| 2.10 | Compare switch, LED and COM-NO pair for all eight relays, one at a time | Switch n drives LED n and COMn-NOn (sketch order: PCA9538 bits 0-7). If not, correct `RELAY_BIT` in the sketch and note the real order here. Note whether you measured the contacts or only looked at the LEDs | | Real order: |
| 2.11 | Switch all eight ON | All eight relays click, all LEDs on, register 8 = 255 | | |
| 2.12 | Click "All relays OFF" | All relays OFF, the eight switches move to OFF by themselves | | |
| 2.13 | Modbus tool: write 1 to holding register 2 (function code 6) | Relay 3 ON, dashboard follows within ~1 s | | |
| 2.14 | Modbus tool: write 5 to holding register 8 | Relays 1 and 3 ON, all others OFF | | |
| 2.15 | Modbus tool: write 256 to holding register 8 | Exception 3 (illegal data value), relays unchanged | | |
| 2.16 | Modbus tool: write 2 to holding register 0 | Exception 3 (illegal data value), relay unchanged | | |
| 2.17 | Modbus tool: write 1,0,1,0,1,0,1,0 to registers 0-7 (function code 16) | Relays 1, 3, 5 and 7 ON | | |
| 2.18 | Reload the dashboard page while a relay is ON | Switch and indicator show the real state | | |
| 2.19 | Connect a low-voltage load (for example a 24 V lamp, well under 5 A) through COM and NO of relay 1 and switch it | Load energises and de-energises with the switch | | Load: |
| 2.20 | Optional: loads on several relays at once, within the module's limits | All switch correctly, the X1 does not reset | | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch relay 1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. Relay 1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, relay 1 still ON | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 with relay 1 ON | All relays OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 3.4 | Restart Node-RED with relay 1 ON | Flow starts, dashboard works, switch 1 shows ON | | |
| 3.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch relay 1 ON, stop Node-RED | Relay 1 switches OFF about 10 s after the last request | | |
| 3.6 | Unplug Ethernet from the NORVI X1, then switch a relay on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |
| 3.7 | Power down and remove the X-R8, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows X-R8 module NOT RESPONDING, writes answer with exception 4 | | |
| 3.8 | Power down, put the X-R8 back, power up | The sketch finds the module and the relays work again | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours, switching relays now and then | No freezing, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log and the Serial Monitor after the run | No repeated errors, timeouts or "NOT RESPONDING" messages | | |


