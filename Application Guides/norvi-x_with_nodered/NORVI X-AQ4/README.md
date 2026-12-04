# NORVI X-AQ4 – 4 analog outputs (0-10 V, 4-20 mA per channel)

Node-RED flow and NORVI X1 firmware for the X-AQ4 (4 analog outputs, 0-10 V; 4-20 mA per channel is a setting). The dashboard shows: 4 output sliders (V), 4 ON/OFF switches, All outputs OFF button, output indicators, output table, X-AQ4 module status, online/offline indicator.

**Status: working on hardware.** The tester confirmed that the AQ4 package (sketch and dashboard) works on a real X1 + X-AQ4. Which checklist items were measured (meter readings, each channel) was not recorded. The sketch uses the same I2C protocol as NORVI's working X-AQ4 master sketch (IO38 `PORT_RST` driven HIGH, mode byte at register 1, DAC codes at registers 3, 5, 7 and 9, an enable mask at register 25, and a read of the module registers once per second). It passed PC tests against a simulated X-AQ4 and Modbus client, and the flow's function nodes were run in Node.js. Run the test checklist at the end of this file on your own unit with **no actuator connected** first.

The X-AQ4 is an **output** module, so this flow writes to the X1 as well as reading from it. An analog output can start a motor, change a VFD speed or move a valve. Test with a multimeter on the terminals first. **All four channels are 0-10 V outputs** by default. A channel can be changed to a 4-20 mA output with `CURRENT_CHANNELS` in the sketch (see the table below). **All channels start OFF** (high impedance) at power-up and must be switched ON.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `ANORVI X-Q4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-AQ4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Results

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard1.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor1.png" width="1000" alt="My image">

## Hardware

Seat the X-AQ4 on the expansion bus of the X1 with the power off. Connect the input of the actuator or meter to AOUT1-AOUT4 and its return to the AGND terminal. The module is controlled through an STM32 over I2C (SDA = IO8, SCL = IO9). The I2C address is set with the four DIP switches: all OFF = 0x5F (default), DIP 1 ON = 0x57, and so on up to all ON = 0x50. The sketch uses the address `AQ4_ADDR` and does not scan, so it must match the DIP switches.

## Required module firmware (X-AQ4 slave)

The sketch needs the X-AQ4's I2C slave firmware that has the enable mask and ON value registers (registers 25 to 33) and the fail-safe handling described in NORVI's master sketch. If your module has older slave firmware, the channels may never switch ON.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware). Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The Serial Monitor prints `HB n | status 1 | enabled 0x0 | outputting 0x0 | CH1 0.00 ...` once per second. No extra library is needed besides `Ethernet`. Settings you may change at the top of the sketch:

| Setting | Default | Meaning |
|---|---|---|
| `AQ4_ADDR` | `0x5F` | I2C address of the X-AQ4. Must match the DIP switches (0x50-0x5F) |
| `CURRENT_CHANNELS` | `0x00` | Which channels are 4-20 mA outputs: bit 0 = CH1 ... bit 3 = CH4. `0x00` = all four are 0-10 V. For example `0x0C` makes CH3 and CH4 4-20 mA. If you change it, set the same value at the top of the **Value to register** and **Decode AQ4 data** functions in the flow, and change the range of that channel's slider to 4-20 |
| `COMM_TIMEOUT_MS` | `0` (off) | If above 0, all channels are switched OFF when no Modbus request has arrived for this long |
| `USE_DHCP` | `true` | `false` = use the static IP in the sketch |

The X1 reads the module once per second. The module goes into its own fail-safe state if this stops, so do not remove that loop.

## Import and settings

Import `ANORVI X-Q4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read AQ4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor. The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/aq4`.

| Widget | What it does |
|---|---|
| CH1-CH4 sliders | Output in volts (0-10 V). The value is written when you release the slider |
| CH1-CH4 ON/OFF switches | ON makes the channel output its value. OFF makes it high impedance. A channel starts at the slider value when switched ON |
| All outputs OFF | Switches all four channels OFF |
| Output indicators | Per channel: output type, commanded value, a bar and the state (ON, OFF or NOT OUTPUT) |
| Connection | ONLINE while the heartbeat keeps changing, OFFLINE after 5 s without a change |
| X-AQ4 module (I2C) | OK, FAIL-SAFE (communication), HARDWARE FAULT with the alert bits, or NOT RESPONDING |
| AQ4 Table | Channel, terminals, output type, state and commanded value |

The value shown is **what the X1 commanded, not a measurement**. The X-AQ4 has no readback of the real terminal. The state NOT OUTPUT means the channel is switched ON but the module is not outputting (fail-safe or a hardware fault).

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 9, poll every 1 s.

Write: holding registers 0-4 only, function code 6 (single) or 16 (multiple).

| Function | Register type | Address | Count | Data type | Scaling | Access | Notes |
|---|---|---|---|---|---|---|---|
| Output CH1-CH4 | Holding / input register | 0-3 | 4 | Unsigned 16-bit | 0.01 V | read / write | 0 to 1000 (0.00-10.00 V). A channel set to 4-20 mA with `CURRENT_CHANNELS` uses 0.01 mA instead, 400 to 2000 (4.00-20.00 mA). A value outside the range is rejected with exception 3 |
| Enable mask | Holding / input register | 4 | 1 | Unsigned 16-bit | none | read / write | Bit 0 = CH1 ... bit 3 = CH4. 1 = ON, 0 = OFF (high impedance). Values above 15 are rejected with exception 3 |
| Heartbeat | Holding / input register | 5 | 1 | Unsigned 16-bit | none | read only | +1 every second. The flow shows OFFLINE if it does not change for 5 s |
| Module status | Holding / input register | 6 | 1 | Unsigned 16-bit | none | read only | 0 = not answering on I2C, 1 = OK, 2 = fail-safe (communication fault latched), 3 = hardware fault |
| Channels outputting | Holding / input register | 7 | 1 | Unsigned 16-bit | none | read only | Bit n = CH(n+1) is really outputting (reported by the module) |
| Hardware alert bits | Holding / input register | 8 | 1 | Unsigned 16-bit | none | read only | Latched alert bits of the module (non-zero with status 3) |

Writing registers 5-8 is answered with exception 2 (illegal data address). If the X1 cannot write to the module over I2C, the write is answered with exception 4 and the registers are not changed.

All channels start OFF at power-up at 0.00 V (4.00 mA for a current channel). When a channel is switched ON it outputs the value in its output register. A value can be written while the channel is OFF; it is stored and used when the channel is switched ON.

I2C side (from NORVI's X-AQ4 master sketch): address 0x5F with all DIP switches OFF (0x50-0x5F). IO38 (`PORT_RST`) is driven HIGH first. The X1 writes pointer 1 = the config byte (`CURRENT_CHANNELS`, bit n: 0 = voltage, 1 = current; default 0x00 = all voltage), pointers 3, 5, 7 and 9 = 13-bit DAC code of CH1-CH4 (high byte first), pointers 11-19 = fail-safe settings, pointers 26, 28, 30 and 32 = ON value of CH1-CH4, pointer 25 = enable mask, and reads 24 bytes (registers 1-24) once per second. The DAC code is `value / 11 V × 8191` for a voltage channel and `value / 25 mA × 8191` for a current channel (current limited to 4-20 mA). The module has no readback of the real terminal, so the registers show the commanded values only.

## Troubleshooting

If the Serial Monitor says the X-AQ4 was not found, power down, reseat the module and check that `AQ4_ADDR` matches the DIP switches (0x50-0x5F). If nothing comes out of a terminal, check that the channel is switched **ON** (all channels start OFF), that you measure between AOUTx and AGND, and that the indicator says ON and not NOT OUTPUT. If you set a channel to 4-20 mA, it needs a closed loop: connect a receiver, or a 250 ohm resistor between AOUTx and AGND and measure the voltage across it (20 mA gives 5 V). If the module status shows FAIL-SAFE or HARDWARE FAULT, the X1 asks the module to recover automatically; if it stays, check the 24 V supply and the module's slave firmware. If a write fails, the status under the write node changes from green "active" and the error appears in the debug sidebar. The **Write responses** debug node is switched off by default; turn it on to see the confirmation of every write. With `AQ4_DUMP` set to 1 the Serial Monitor also prints the module registers 1..24 in hex once per second (default 0, for troubleshooting only). If Node-RED shows "retrying", the X1 cannot be reached: the Serial Monitor prints `IP from DHCP:` or `Static IP:` and, in every status line, `eth link ON` or `OFF (no cable)`. A `Static IP: 192.168.1.100` only works if your PC is on 192.168.1.x. Otherwise set `USE_DHCP` to false and enter an unused address from your own network.

## Test checklist

Test the flow `ANORVI X-Q4 - JSON.json` on a real NORVI X1 + X-AQ4. The firmware follows NORVI's working AQ4 master sketch, but the Modbus version has not been run on hardware yet, so every result below is open.

Safety: an analog output can start a motor, change a VFD speed or move a valve. Do all of section 2 with **no actuator connected**: only a multimeter on the AOUTx and AGND terminals. All four channels are 0-10 V outputs by default (meter on DC volts). If you set a channel to 4-20 mA with `CURRENT_CHANNELS`, put a 250 ohm resistor between AOUTx and AGND and measure the voltage across it (4-20 mA gives 1-5 V). Connect an actuator or receiver only after the outputs match the dashboard.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| X-AQ4 I2C address (DIP) | |
| X-AQ4 slave firmware version | |
| Meter used | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware, open Serial Monitor (115200) | Prints "X-AQ4 at I2C 0x5F: configured", the IP address, and HB lines with status 1 | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read AQ4 shows green "active" | | |
| 1.3 | Modbus test tool: read 9 registers from address 0 | Values match the dashboard (0,0,0,0,0,heartbeat,1,0,0 at start) | | |
| 1.4 | Dashboard opens at `/dashboard/aq4` | All widgets visible, X-AQ4 module shows OK, all switches OFF | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off, sliders usable by touch | | |
| 1.6 | 24 V supply on the X1, module power LED on | LED on | | |
| 1.7 | Meter on AOUT1 and AGND, then power-cycle the X1 and press its reset button. Repeat for AOUT2-AOUT4 | No voltage or current appears at power-up and reset (all channels OFF) | | |
| 1.8 | Change the DIP switches to another address, set `AQ4_ADDR` to match, flash | The Serial Monitor says "configured" at the new address. Set it back afterwards | | |

### 2. Outputs (no actuator connected)

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | CH1 slider at 5 V, switch still OFF | The terminal stays at 0 V. The indicator shows 5.00 V and state OFF | | Meter: |
| 2.2 | Switch CH1 ON | About 5.00 V on AOUT1. State ON | | Meter: |
| 2.3 | CH1 slider to 0 V, then 2.5 V, 7.5 V and 10 V | The meter follows within about 1 % of full scale. Note the readings | | Readings: |
| 2.4 | Switch CH1 OFF | The terminal goes to high impedance (0 V on the meter) and the state shows OFF | | |
| 2.5 | Repeat 2.1-2.4 on CH2 (AOUT2) | Same results. Only CH2 changes | | Meter: |
| 2.6 | Repeat 2.1-2.4 on CH3 (AOUT3) | Same results. Only CH3 changes | | Meter: |
| 2.7 | Repeat 2.1-2.4 on CH4 (AOUT4) | Same results. Only CH4 changes | | Meter: |
| 2.8 | Slider at 10 V on each channel in turn | About 10 V on each terminal | | Meter: |
| 2.9 | Move a slider and check the other three terminals | They do not change | | |
| 2.10 | Optional: set `CURRENT_CHANNELS` to 0x0C (and the same in the two flow functions and the CH3/CH4 slider range), flash, switch CH3 ON at 4 mA and 20 mA with a 250 ohm resistor on AOUT3-AGND | About 1.0 V and 5.0 V across the resistor. Set it back to 0x00 afterwards | | Meter: |
| 2.11 | Switch all four channels ON at different values, then press All outputs OFF | All four outputs go to high impedance and all switches turn OFF | | |
| 2.12 | With CH1 ON at 5 V, drag the slider while watching the meter | The output follows when you release the slider, no jump or spike | | |
| 2.13 | Write register 4 = 15 with a Modbus tool | All four channels turn ON. Write 0 turns them OFF | | |
| 2.14 | Write register 0 = 1001 with a Modbus tool | It is rejected with exception 3 and the register does not change | | |

### 3. Status and recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Dashboard heartbeat and Connection line | Connection ONLINE, X-AQ4 module OK | | |
| 3.2 | Unplug Ethernet from the X1 | Connection shows OFFLINE within about 5 s. The outputs keep their values (unless `COMM_TIMEOUT_MS` is set) | | |
| 3.3 | Plug Ethernet back in | Connection returns to ONLINE by itself | | Recovery time: |
| 3.4 | Power-cycle the X1 | All channels start OFF. Dashboard recovers by itself | | |
| 3.5 | Restart Node-RED | Flow starts and dashboard works again. Switches and sliders show the real state | | |
| 3.6 | Set `COMM_TIMEOUT_MS` to 5000, flash, switch CH1 ON, stop Node-RED for 10 s | CH1 switches OFF after about 5 s. Set it back to 0 afterwards | | |
| 3.7 | Reseat or power down the X-AQ4 for a moment, then restore it | Module status shows NOT RESPONDING and then OK or FAIL-SAFE and then OK. Outputs that were ON come back ON | | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours with CH1 at 5 V and CH3 at 7.5 V | No freezing, no errors in the Node-RED log, the outputs stay within the accuracy of 2.3 | | Duration: |
| 4.2 | Check the debug sidebar and the Serial Monitor after the run | No repeated errors or I2C failures | | |

### Summary

Overall result: PASS / FAIL

Issues found and fixes made:
