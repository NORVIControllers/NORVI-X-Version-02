# NORVI X-DI16 – 16 isolated digital inputs

Node-RED flow and NORVI X1 firmware for the X-DI16 (16 optically isolated 24 V DC digital inputs, sinking or sourcing, one shared DCOM). The dashboard shows: 16 ON/OFF indicators, state history chart, input table, X-DI16 module status, online/offline indicator.

**Status: not yet tested on hardware.** The sketch was syntax-checked on a PC and the flow's function nodes were run in Node.js with sample data. Nothing has run on a real X-DI16 or in Node-RED with the real module yet. The package follows the X-DA8 package (an input module on an I2C expander) and the X-Q16 package (same PCA9555 expander and addresses). Please check these **unverified** points with section 2 of the checklist: which expander pin belongs to which terminal (IN1-IN16 are assumed to be port 0 bits 0-7 followed by port 1 bits 8-15, in order), and which level means "input ON" (assumed LOW, the user guide does not say).

The X-DI16 is an **input** module, so the flow only reads. It reports ON or OFF only and cannot measure the voltage. For a measured voltage use an analog input module such as the X-AV4.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-DI16 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `flow-editor.png` | Screenshot of the flow in the Node-RED editor |
| `dashboard.png` | Screenshot of the dashboard |
| `NORVI X-DI16 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor di16.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard di16.png" width="1000" alt="My image">

## Hardware

Seat the X-DI16 on the expansion bus of the X1 with the power off. The module takes its 24 V supply from the expansion port and has no separate supply terminal. Wire each field signal to IN1-IN16 and the signal return to **DCOM** (the terminal block has two DCOM terminals, 17 and 18). An input reads ON above 15 V DC and OFF below 5 V DC (0-30 V DC range, about 7 mA at 24 V). The bi-directional opto-couplers accept sourcing (PNP) sensors, sinking (NPN) sensors and dry contacts, but all sixteen inputs share one DCOM, so **choose one wiring style for the whole module**:

| Field device | Wiring |
|---|---|
| Sourcing (PNP) sensor | Signal output to INx, sensor negative / ground to DCOM |
| Sinking (NPN) sensor | Signal output to INx, sensor positive to the 24 V supply, DCOM to the same supply ground |
| Dry contact | Wired as in the user guide's diagram: 24 V supply positive, through the contact, to INx; supply ground to DCOM |

The module is read over I2C (SDA = IO8, SCL = IO9) and uses no other GPIO of the X1.

## I2C address

The module uses a PCA9555 16-bit expander. The user guide and the datasheet agree on the address table:

| DIP 1 | DIP 2 | DIP 3 | DIP 4 | Address |
|---|---|---|---|---|
| OFF | OFF | OFF | x | 0x27 (default) |
| ON | OFF | OFF | x | 0x26 |
| OFF | ON | OFF | x | 0x25 |
| ON | ON | OFF | x | 0x24 |
| OFF | OFF | ON | x | 0x23 |
| ON | OFF | ON | x | 0x22 |
| OFF | ON | ON | x | 0x21 |
| ON | ON | ON | x | 0x20 |

DIP 4 is not used. The pin tables also mention a PCA9539 at `0x75`: those pins (CS1-CS4, P1_1...) belong to the CPU side of the expansion port, so `0x75` is taken to be the X1's own expander, **not** the X-DI16. The sketch talks only to `DI16_ADDR` (default `0x27`) and never to `0x75`. It does **not** scan `0x20`-`0x27`, because other I2C expanders use that range too. If you change the DIP switches, change `DI16_ADDR` to match, and give two modules on the same bus different addresses. The datasheet mentions "Direct GPIO" as the interface in one table; the block diagram and the user guide show I2C, which is what the sketch uses.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware), with the X-DI16 user guide's Tools settings (USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). No extra library is needed: the sketch talks to the PCA9555 directly. The sketch contains the same small `ModbusServer` wrapper as the X-Q16 sketch, needed because Ethernet library 2.0.2 does not implement `begin(uint16_t)`, which the ESP32 core 2.0.x declares as pure virtual. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `DI16_ADDR` | `0x27` | I2C address of the X-DI16 (DIP 1-3). Only this address is used |
| `INPUT_ACTIVE_LEVEL` | `0` | Expander bit value when an input is ON (0 = LOW, 1 = HIGH). Not yet checked on hardware. Change it if every input shows the opposite state |
| `IN_BIT` | `{0, 1, 2, ... 15}` | Expander bit for IN1-IN16: IN1-IN8 = port 0 bits 0-7, IN9-IN16 = port 1 bits 8-15, in order. From the user guide's test sketch, not yet checked on hardware. The X-Q16 numbers port 1 in reverse for its outputs, so if IN9-IN16 come out mirrored, use `8..15` reversed (`15, 14, ... 8`) |
| `READ_MS` | `5` | How often the inputs are read |

The Serial Monitor prints `HB n | IN1-16 0000000000000000 | RAW 0xFFFF | X-DI16 OK` once per second (one digit per input, IN1 first, `1` = ON). `RAW` is the 16-bit word read from the PCA9555 (bit 0 = port 0 pin 0). With nothing connected it shows the idle level of all bits; use it to check the active level and the bit order. There is no debounce: the registers follow the inputs.

## Import and settings

Import `NORVI X-DI16 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read DI16**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)).

## Dashboard

Open `http://<node-red-host>:1880/dashboard/di16`.

| Widget | What it shows |
|---|---|
| Input status | One line with the state of IN1-IN16 (or "X-DI16 not responding") |
| Input indicators | One indicator per input: green = ON (above 15 V), grey = OFF (below 5 V). Shows `--` if the module does not answer |
| Input state history | Step chart of each input over the last 10 minutes (1 = ON, 0 = OFF) |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-DI16 module (I2C) | OK while the PCA9555 answers on I2C, NOT RESPONDING if it does not |
| DI16 Table | Input, PCA9555 pin, state and voltage level |

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 19, poll every 1 s. The module is read only.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Input state IN1-IN16 | Input register | 0-15 | 16 | Unsigned 16-bit | none | 1 = ON (above 15 V), 0 = OFF (below 5 V). All 0 while the module does not answer |
| Input bitmask | Input register | 16 | 1 | Unsigned 16-bit | none | bit 0 = IN1 ... bit 15 = IN16 (value 0-65535) |
| Heartbeat | Input register | 17 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |
| X-DI16 module status | Input register | 18 | 1 | Unsigned 16-bit | none | 1 = the PCA9555 answers on I2C and is set up as inputs, 0 = not answering |

If the PCA9555 loses its setup (for example after a power dip), the sketch sets it up again within one second.

## Troubleshooting

If the Serial Monitor says the X-DI16 was not found, power down, reseat the module and check the DIP switches (DIP 1-3 only), that no other module uses the same I2C address, and `DI16_ADDR`. If every input shows the opposite state, change `INPUT_ACTIVE_LEVEL` to `1`. If an input stays OFF, check that the signal is above 15 V, that DCOM is connected to the return of the same supply, and that all sixteen inputs use the same wiring style (all sourcing or all sinking). If the wrong input reacts, compare terminal, LED and dashboard in test 2.9 of the checklist and change `IN_BIT`. For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-DI16 - JSON.json` on a real NORVI X1 + X-DI16. Nothing in the DI16 package has run on hardware yet, so every result below is open.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-DI16 I2C address (DIP setting) | |
| Wiring style used (sourcing / sinking / dry contact) | |
| Node-RED version | v5.0.10 |
| Node.js version | v24.23.0 |
| node-red-contrib-modbus | 5.62.1 |
| @flowfuse/node-red-dashboard | 1.37.0 |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-DI16 at I2C 0x27: found", the IP address, and HB lines with IN1..IN16 all 0 and X-DI16 OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read DI16 shows green "active" | | |
| 1.3 | Modbus test tool: read 19 input registers from address 0 | Values match the dashboard (inputs 0, register 18 = 1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/di16` | All widgets visible | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | Change the DIP switches to another address, set `DI16_ADDR`, flash | Serial Monitor shows the module found at the new address | | DIP: |

### 2. Inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Nothing connected, read the `RAW` value in the Serial Monitor | All 16 bits at the same idle level. Note it: 0xFFFF means idle HIGH (active LOW is correct), 0x0000 means idle LOW (set `INPUT_ACTIVE_LEVEL` to 1) | | RAW idle: |
| 2.2 | Apply 24 V to IN1 (return on DCOM) | Module LED 1 lights, IN1 shows ON, green; Serial Monitor shows IN1 as 1 | | |
| 2.3 | Remove the signal from IN1 | IN1 shows OFF, grey | | |
| 2.4 | If IN1 shows the opposite state | Change `INPUT_ACTIVE_LEVEL`, re-flash and repeat 2.2-2.3 | | |
| 2.5 | Repeat for IN2 to IN8, one at a time | Only the tested input changes | | |
| 2.6 | Repeat for IN9 to IN16, one at a time | Only the tested input changes | | |
| 2.7 | All sixteen inputs ON together | All sixteen show ON, bitmask register 16 = 65535 | | |
| 2.8 | Module LED for each input | LED n lights while input n is ON | | |
| 2.9 | Compare terminal, LED and dashboard for all sixteen inputs | IN n drives LED n and dashboard input n. If IN9-IN16 are mirrored or shifted, correct `IN_BIT` in the sketch and note the real order here | | Real order: |
| 2.10 | Toggle an input | Indicator, status line, table and chart update within ~1 s | | |
| 2.11 | Sinking (NPN) sensor or the sinking wiring from the user guide, all inputs | Inputs read ON when the sensor is active. Do not mix wiring styles on one module | | |
| 2.12 | Optional: a signal just above 15 V and just below 5 V | ON above 15 V, OFF below 5 V | | Voltages: |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, no manual action | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself and the inputs read correctly | | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and dashboard works again | | |
| 3.5 | Power down and remove the X-DI16, power up the X1 without it. Never remove the module while powered | Serial Monitor says NOT FOUND, dashboard shows X-DI16 module NOT RESPONDING and `--` on the inputs | | |
| 3.6 | Power down, put the X-DI16 back, power up | The sketch finds the module and the inputs read again | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with some inputs ON | No freezing, no errors in the Node-RED log | | Duration: |
| 4.2 | Check the debug sidebar / log and the Serial Monitor after the run | No repeated errors, timeouts or "NOT RESPONDING" messages | | |


