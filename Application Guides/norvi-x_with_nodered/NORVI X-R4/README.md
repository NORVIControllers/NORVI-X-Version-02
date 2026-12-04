# NORVI X-R4 – 4 relay outputs

Node-RED flow and NORVI X1 firmware for the X-R4 (4 relay outputs). The dashboard shows: 4 relay switches, All OFF button, relay state indicators, relay table, X-R4 module status, online/offline indicator.

**Status: tested on hardware.** The sketch and flow ran on a real X1 + X-R4: the dashboard shows ONLINE and the module OK, and the tester confirmed that relays 1-4 match switches 1-4 (the method, LEDs or a meter, was not recorded). The full checklist results are not recorded in this repository. Still work through the test checklist at the end of this file with **no load connected** first on your own unit.

The X-R4 is an **output** module (4 relays), so this flow writes to the X1 as well as reading from it. Switching a relay can start a motor, open a valve or switch mains voltage. The relay contacts are rated 5 A at 250 V AC or 30 V DC per channel. Disconnect all power before wiring, and only qualified staff should wire mains loads.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-R4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-R4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Results

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard4.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor4.png" width="1000" alt="My image">

## Hardware

Seat the X-R4 on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port and needs no separate supply for its logic. Each channel is a single-pole, normally open contact with a COM and a NO terminal (NO1/COM1 to NO4/COM4). Connect one side of the field supply to COM, and the load between NO and the return of the field supply. The relay only closes when the firmware switches the channel on. The relays are controlled through a PCA9538 over I2C (SDA = IO8, SCL = IO9, reset = IO21), so the module does not use any other X1 pin. The I2C address is set with DIP 1 and 2: both OFF = 0x73 (default), DIP 1 ON = 0x72, DIP 2 ON = 0x71, both ON = 0x70. DIP 3 and 4 are not used.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware). The X-R4 user guide uses these Tools settings: USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**. Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)); it also prints whether the X-R4 was found at its I2C address. The sketch switches all relays OFF at power-up. Settings you may change:

| Setting | Default | Meaning |
|---|---|---|
| `R4_ADDR` | `0x73` | I2C address of the X-R4. Must match the DIP switches |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all relays switch OFF when no Modbus request arrives for this many milliseconds, for example `10000` |
| `RELAY_BIT` | `{0, 1, 2, 3}` | PCA9538 output bit for relays 1-4, from the user guide test code. Confirmed on hardware: relay n matches switch n (see Troubleshooting below if your module differs) |

## Import and settings

Import `NORVI X-R4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read R4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/r4`.

| Widget | What it shows |
|---|---|
| Relay 1-4 switches | Switch a relay ON or OFF |
| All relays OFF | Switches all four relays OFF |
| Relay indicators | One per relay: green = ON (COM-NO closed), grey = OFF (COM-NO open) |
| Relay status | One line with the state of R1-R4 |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-R4 module (I2C) | OK while the X1 can talk to the X-R4 over I2C, NOT RESPONDING otherwise |
| R4 Table | Relay, terminals, state and contact |

The indicators show what the X1 has commanded and read back from the PCA9538. The X-R4 has no contact feedback, so they do not show that a contact is really closed or that a load is connected. Use the module LEDs and a meter for that. The switches follow the real state, so they move by themselves when a relay is changed from another place (the All OFF button or a Modbus tool). If Node-RED or the network stops while a relay is ON, the relay stays ON unless you enable `COMM_TIMEOUT_MS`. If the X1 loses contact with the X-R4, a write is answered with Modbus exception 4 and nothing changes; the sketch also sets the module up again if its PCA9538 was reset (for example by a power dip).

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 7, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 0-4.
Relays: relay n = PCA9538 output bit n-1 (I2C address 0x73 by default, SDA = IO8, SCL = IO9). Taken from the user guide and confirmed on hardware (relay n matches switch n).

The block is the same for function codes 3 and 4. Registers 0-4 can also be written.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Relay state R1-R4 | Holding / input register | 0-3 | 4 | Unsigned 16-bit | read / write | 1 = ON (COM-NO closed), 0 = OFF (open). Any other value is rejected with exception 3 |
| Relay bitmask | Holding / input register | 4 | 1 | Unsigned 16-bit | read / write | bit 0 = relay 1 ... bit 3 = relay 4. Valid values 0-15. Writing 0 switches all relays OFF |
| Heartbeat | Holding / input register | 5 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s. Writing it gives exception 2 |
| X-R4 module status | Holding / input register | 6 | 1 | Unsigned 16-bit | read only | 1 = the PCA9538 answers on I2C and is set up as outputs, 0 = not answering. Updated once per poll cycle and after a failed write. Writing it gives exception 2 |

A write takes effect at once. A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the I2C write to the X-R4 fails, the answer is exception 4 (slave device failure) and the registers keep their old values. The state registers show what the X1 has commanded; the X-R4 has no contact feedback, so they do not show whether a contact is closed or a load is connected. All relays are OFF after a power-up or reset. If the PCA9538 is reset while running, the sketch sets it up again from the state registers within one poll cycle.

Optional fail-safe: set `COMM_TIMEOUT_MS` in the sketch to a value above 0 (for example 10000) and all relays switch OFF when no Modbus request has arrived for that time. The default is 0 (off).

## Troubleshooting

If the Serial Monitor says the X-R4 was not found, power down, reseat the module and check that `R4_ADDR` matches the DIP switches (0x70-0x73). If relays switch but not in the order of the dashboard, the PCA9538 bit order differs from the one in the sketch (the Q4 showed that a guide can differ from the real unit): compare switch, LED and terminal pair in test 2.6 of the checklist and change `RELAY_BIT`. If a relay clicks but the load does not switch, check the load against 5 A and 250 V AC / 30 V DC and that the load is wired through both COM and NO. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar (this is what the Modbus nodes are expected to do; test 3.6 of the checklist checks it). The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write. The reset line IO21 is driven by the sketch (low for 10 ms at start-up, then high), as the datasheet shows it connected to the PCA9538 reset; if the module is never found, check this first.

## Test checklist

Test the flow `NORVI X-R4 - JSON.json` on a real NORVI X1 + X-R4. The tester reported that the relay order is correct; all other results below are still open.

Safety: the X-R4 switches loads up to 250 V AC / 30 V DC. Do all of section 2 with **no load connected** first. Check the module LEDs and, with a multimeter in continuity mode, each COM-NO pair. Connect a load only after the relays match the switches, and use a low voltage (for example 24 V DC) for the first load test.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-R4 I2C address (DIP) | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-R4 at I2C 0x73: found", the IP address, and HB lines with R1..R4 OFF and "X-R4 OK" | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read R4 shows green "active" | | |
| 1.3 | Modbus test tool: read 7 registers from address 0 | Values match the dashboard (0,0,0,0,0,heartbeat,1 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/r4` | All widgets visible, X-R4 module shows OK | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Check no relay clicks while the X1 boots | No relay switches at power-up or reset | | |

### 2. Relays (no load connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Switch Relay 1 ON in the dashboard | Relay clicks, module LED 1 lights, COM1-NO1 shows continuity, indicator R1 turns green, table shows ON / closed | | |
| 2.2 | Switch Relay 1 OFF | Relay releases, LED 1 off, COM1-NO1 open, indicator grey | | |
| 2.3 | Repeat for Relay 2 | Only relay 2 (LED 2, COM2-NO2) changes | | |
| 2.4 | Repeat for Relay 3 | Only relay 3 (LED 3, COM3-NO3) changes | | |
| 2.5 | Repeat for Relay 4 | Only relay 4 (LED 4, COM4-NO4) changes | | |
| 2.6 | Compare switch, LED and terminal pair for all four relays, one at a time | Switch n drives LED n and COM n-NO n (sketch order: PCA9538 bits 0, 1, 2, 3). If not, correct `RELAY_BIT` in the sketch and note the real order here. Also note whether you measured the contacts or only looked at the LEDs | PASS | Reported by tester: relays match switches. Method (LEDs / meter) not recorded |
| 2.7 | Switch all four ON | All four relays closed, LEDs on, register 4 = 15 | | |
| 2.8 | Click "All relays OFF" | All relays OFF, the four switches move to OFF by themselves | | |
| 2.9 | Modbus tool: write 1 to holding register 2 (function code 6) | Relay 3 ON, dashboard follows within ~1 s | | |
| 2.10 | Modbus tool: write 5 to holding register 4 | Relays 1 and 3 ON, 2 and 4 OFF | | |
| 2.11 | Modbus tool: write 2 to holding register 0 | Exception 3 (illegal data value), relay unchanged | | |
| 2.12 | Modbus tool: write 1,0,1,0 to registers 0-3 (function code 16) | Relays 1 and 3 ON | | |
| 2.13 | Modbus tool: write to register 5 or 6 | Exception 2 (illegal data address) | | |
| 2.14 | Reload the dashboard page while a relay is ON | Switch and indicator show the real state | | |
| 2.15 | Connect a low-voltage load (for example a 24 V DC lamp) to relay 1 and switch it | Load energises and de-energises with the switch | | Load: |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Switch Relay 1 ON, then unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s. Relay 1 stays ON (default `COMM_TIMEOUT_MS` is 0) | | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, relay 1 still ON | | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 with relay 1 ON | All relays OFF after boot, dashboard recovers by itself, switches show OFF | | Recovery time: |
| 3.4 | Restart Node-RED with relay 1 ON | Flow starts, dashboard works, switch 1 shows ON | | |
| 3.5 | Optional: set `COMM_TIMEOUT_MS` to 10000, flash, switch relay 1 ON, stop Node-RED | Relay 1 switches OFF about 10 s after the last request | | |
| 3.6 | Unplug Ethernet from the NORVI X1, then switch a relay on the dashboard | The status under that Write node changes from green "active" and an error appears in the debug sidebar. Nothing changes on the module | | |
| 3.7 | Set `R4_ADDR` in the sketch to a wrong address (for example 0x72), flash, and switch a relay (never reseat the module while powered) | Serial Monitor says "NOT FOUND", dashboard shows X-R4 module NOT RESPONDING, a write fails (exception 4) and nothing switches. Restore `R4_ADDR` afterwards | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours, switching relays now and then | No freezing, no errors in the Node-RED log, X-R4 module stays OK | | Duration: |
| 4.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts or "X-R4 setup lost" messages | | |

### Summary

Overall result:

Issues found and fixes made:
