# NORVI X-DA8 – 8 isolated AC digital inputs (110/230 V AC)

Node-RED flow and NORVI X1 firmware for the X-DA8 (8 opto-isolated 110/230 V AC digital inputs with one common neutral). The dashboard shows: 8 ON/OFF indicators, state history chart, input table, X-DA8 module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch was syntax-checked on a PC and the flow's function nodes were run in Node.js with sample data. Nothing has run on a real X-DA8 or in Node-RED yet. The package follows the X-R4 / X-Q8 packages (same PCA9538 I2C expander) and the X-DI4 dashboard. Please check these **unverified** points with section 2 of the checklist: which PCA9538 bit belongs to which terminal (AC1-AC8 are assumed to be bits IO0-IO7), which level means "AC present" (assumed LOW), and the I2C address (the documents mention more than one, see below).

The X-DA8 is an **input** module, so the flow only reads. It only senses whether AC voltage is present on a terminal. It cannot measure the voltage and it does not distinguish 110 V from 230 V.

> **WARNING – mains voltage.** The inputs are connected to 110/230 V AC. Isolate and verify that the AC circuit is de-energised before making or changing any connection to AC1-AC8 or N. Install and wire the module only if you are a qualified electrician.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-DA8 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `flow-editor.png` | Screenshot of the flow in the Node-RED editor |
| `dashboard.png` | Screenshot of the dashboard |
| `NORVI X-DA8 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor da8.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard da8.png" width="1000" alt="My image">

## Hardware

Seat the X-DA8 on the expansion bus of the X1 with the power off. The module takes its 24 V logic supply from the expansion port and has no separate supply terminal. Wire the phase (line) side of each AC signal (a switch, a contactor auxiliary contact or a sensor output) to the matching terminal AC1-AC8, and the neutral of the **same** AC circuit to the shared **N** terminal. All eight inputs share N, so every input on one module must be referenced to the same neutral: do not mix different phases or isolated AC sources on one module. According to the datasheet each input has an input impedance of about 3.3 kΩ, 1500 Vrms isolation and over-voltage / reverse-polarity protection. Route the AC wiring separately from the expansion bus and CPU wiring.

The module is read over I2C (SDA = IO8, SCL = IO9, reset = IO21) and uses no other GPIO of the X1.

## I2C address

| DIP 1 | DIP 2 | DIP 3 | DIP 4 | Address |
|---|---|---|---|---|
| OFF | OFF | x | x | 0x73 |
| ON | OFF | x | x | 0x72 |
| OFF | ON | x | x | 0x71 |
| ON | ON | x | x | 0x70 |

DIP 3 and 4 are not used. The pin tables in the user guide and the datasheet also mention a PCA9539 at `0x75`: those pins (CS1-CS4, P1_1...) belong to the CPU side of the expansion port, so `0x75` is taken to be the X1's own expander, **not** the X-DA8. The sketch tries `DA8_ADDR` (default `0x73`) first and then scans `0x70`-`0x73`. It never writes to `0x75`. The Serial Monitor prints the address it found. The sketch drives **one** PCA9538 module: do not put an X-DA8 on the same address as an X-Q8 or X-R4, and give two modules different DIP addresses.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-DA8 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). No extra library is needed: the sketch talks to the PCA9538 directly. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `DA8_ADDR` | `0x73` | I2C address tried first. 0x70-0x73 are scanned if it does not answer |
| `INPUT_ACTIVE_LEVEL` | `0` | PCA9538 bit value when AC is present (0 = LOW, 1 = HIGH). Not yet checked on hardware. Change it if every input shows the opposite state |
| `IN_BIT` | `{0, 1, 2, 3, 4, 5, 6, 7}` | PCA9538 bit (IO0-IO7) for AC1-AC8. From the block diagram and by analogy with the X-R4, not yet checked on hardware |
| `SAMPLE_MS` | `1` | How often the expander is read |
| `WINDOW_MS` | `100` | An input is ON if it was active at least once in this time |

**Why a sampling window?** An AC signal behind an opto-coupler is a pulse train at line frequency (50/60 Hz), not a steady level, so a single read can hit a gap and report OFF. The sketch reads the expander every millisecond and reports an input as ON if it was active at least once in the last 100 ms (several line cycles). The consequence is that an input turns OFF about 100 ms after the AC signal is removed. The inputs are meant for presence detection, not for measuring pulses.

The Serial Monitor prints `HB n | AC1 ON | AC2 OFF ... | RAW 0xNN | X-DA8 OK` once per second. `RAW` is the byte read from the PCA9538 (one bit per input, last sample of the second). With nothing connected it shows the idle level of all eight bits; use it to check the active level and the bit order.

## Import and settings

Import `NORVI X-DA8 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read DA8**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)).

## Dashboard

Open `http://<node-red-host>:1880/dashboard/da8`.

| Widget | What it shows |
|---|---|
| Input status | One line with the state of AC1-AC8 (or "X-DA8 not responding") |
| Input indicators | One indicator per input: green = ON (AC present), grey = OFF (no AC). Shows `--` if the module does not answer |
| Input state history | Step chart of each input over the last 10 minutes (1 = ON, 0 = OFF) |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-DA8 module (I2C) | OK while the PCA9538 answers on I2C, NOT RESPONDING if it does not |
| DA8 Table | Input, PCA9538 bit, state and AC signal |

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 11, poll every 1 s. The module is read only.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Input state AC1-AC8 | Input register | 0-7 | 8 | Unsigned 16-bit | none | 1 = ON (AC voltage present), 0 = OFF. All 0 while the module does not answer |
| Input bitmask | Input register | 8 | 1 | Unsigned 16-bit | none | bit 0 = AC1 ... bit 7 = AC8 (value 0-255) |
| Heartbeat | Input register | 9 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |
| X-DA8 module status | Input register | 10 | 1 | Unsigned 16-bit | none | 1 = the PCA9538 answers on I2C and is set up as inputs, 0 = not answering |

If the PCA9538 loses its setup (for example after a power dip) or the module is plugged in late, the sketch finds it and sets it up again within one second.

## Troubleshooting

If the Serial Monitor says the X-DA8 was not found, power down, reseat the module and check the DIP switches (DIP 1 and 2 only), that no other module uses the same I2C address, and `DA8_ADDR`. If every input shows the opposite state, change `INPUT_ACTIVE_LEVEL` to `1`. If an input stays OFF, check that the AC signal is really present between ACx and N, that N is connected to the neutral of the same circuit, and that the module LED for that input lights. If an input flickers, the AC signal is weak or noisy: compare with the LED and increase `WINDOW_MS`. If the wrong input reacts, compare terminal, LED and dashboard in test 2.8 of the checklist and change `IN_BIT`. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-DA8 - JSON.json` on a real NORVI X1 + X-DA8. Nothing in the DA8 package has run on hardware yet, so every result below is open.

Safety: the inputs carry mains voltage. Use a fused test cable or a switch rated for the voltage, de-energise the circuit before every change of wiring, and have the work done by a qualified electrician. For the first tests a low AC voltage is safer if the module's threshold allows it; note the voltage used.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-DA8 I2C address found (Serial Monitor) | |
| DIP switch setting | |
| AC voltage and frequency used | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-DA8 at I2C 0x..: found" (note the address), the IP address, and HB lines with AC1..AC8 OFF and X-DA8 OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read DA8 shows green "active" | | |
| 1.3 | Modbus test tool: read 11 input registers from address 0 | Values match the dashboard (inputs 0, register 10 = 1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/da8` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Change DIP 1 / DIP 2 to another address and restart | The sketch finds the module at the new address (Serial Monitor). Note the DIP setting and the address | | |

### 2. Inputs (AC circuit de-energised while wiring)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected, read the `RAW` value in the Serial Monitor | All eight bits at the same idle level. Note it: 0xFF means idle HIGH (active LOW is correct), 0x00 means idle LOW (set `INPUT_ACTIVE_LEVEL` to 1) | | RAW idle: |
| 2.2 | Apply AC to AC1 (neutral on N) | Module LED 1 lights, AC1 shows ON, green; Serial Monitor shows AC1 ON | | |
| 2.3 | Remove the AC from AC1 | AC1 shows OFF within ~1.2 s, grey | | |
| 2.4 | If AC1 shows the opposite state | Change `INPUT_ACTIVE_LEVEL`, re-flash and repeat 2.2-2.3 | | |
| 2.5 | Repeat for AC2 | Only AC2 changes | | |
| 2.6 | Repeat for AC3 and AC4 | Only the tested input changes | | |
| 2.7 | Repeat for AC5, AC6, AC7 and AC8 | Only the tested input changes | | |
| 2.8 | Compare terminal, LED and dashboard for all eight inputs | AC n drives LED n and dashboard input n. If not, correct `IN_BIT` and note the real order here | | Real order: |
| 2.9 | All eight inputs ON together | All eight show ON, bitmask register 8 = 255 | | |
| 2.10 | Apply AC to AC1 and watch the dashboard for 5 minutes | The state stays ON without flickering (checks the sampling window) | | |
| 2.11 | Switch an input on and off by hand | Indicator, status line, table and chart update within ~1 s | | |
| 2.12 | Optional: 110 V AC and 230 V AC on the same input, one after the other | Both read ON | | |
| 2.13 | Optional: a low AC or very weak signal | Note the lowest voltage that still reads ON | | Voltage: |
| 2.14 | Check the chart and the table | Chart follows the inputs, table agrees with the indicators | | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself and the inputs read correctly | | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and the dashboard works | | |
| 3.5 | Power down and remove the X-DA8, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows X-DA8 module NOT RESPONDING and `--` on the inputs | | |
| 3.6 | Power down, put the X-DA8 back, power up | The sketch finds the module and the inputs read again | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with one input ON | No freezing, no flicker, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log and the Serial Monitor after the run | No repeated errors, timeouts or "NOT RESPONDING" messages | | |


