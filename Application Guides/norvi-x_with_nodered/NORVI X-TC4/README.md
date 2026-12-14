# NORVI X-TC4 – 4-channel K-type thermocouple module

Node-RED flow and NORVI X1 firmware for the X-TC4 (4 K-type thermocouple inputs, 0 °C to about +1024 °C). The dashboard shows: 4 temperature gauges, history chart, channel table (temperature, status), online/offline indicator.

The flow only reads the module over Modbus TCP.

**Status: working on hardware.** The tester ran the sketch and flow on a real X1 + X-TC4: the dashboard shows ONLINE, a connected K-type thermocouple on CH1 reads a plausible room temperature and the status shows OK, and the three channels with no thermocouple show FAULT 1 with the gauge parked at -50 (see the screenshots). Which checklist items were measured (reference thermometer, hot and ice-water tests, recovery tests) was not recorded. The sketch also compiled and passed PC tests against a simulated X-TC4 (24 checks: good and open-circuit channels, negative and +1023.75 °C values, a bad CRC, a wrong channel number, a short reply, a module that does not answer, recovery, and the Modbus replies and exceptions), and the flow's function nodes were run in Node.js (11 checks). The I2C protocol in the sketch follows the code excerpts in the X-TC4 user guide and NORVI's X-TC4 test sketch (command `0x01`, channel numbers, 15 ms wait, 8 bytes per channel with a CRC-8). Run the test checklist at the end of this file on your own unit.

**Known behaviour.**
- A channel with no thermocouple reports **fault code 1** (seen on hardware). The guide does not list what other fault values mean, so the flow shows any non-zero value as `FAULT n` and treats the channel as invalid.
- After a thermocouple is unplugged, the channel can keep showing its last temperature for **several seconds** before the fault appears. This was seen on hardware. The sketch decodes the fault byte on every poll and marks the channel invalid at once, so the delay is not added by the sketch or the flow (they add at most 1 s of polling); it comes from the X-TC4 module or from the Modbus client, and the cause was not confirmed. To measure it, set `SHOW_RAW true` and `POLL_MS 250`, unplug a thermocouple and watch when byte 6 of the raw line changes. If the module itself is slow, ask NORVI support (support@norvi.io).
- The first byte of each 8-byte reply is not described in the guide, so the sketch does not check it. The sketch checks the channel number (byte 1) and the CRC-8 (byte 7, polynomial `0x8C`, same as the X-RTD4 and NORVI's test sketch).
- The sketch asks for one channel per I2C request (`TC_CHUNK 1`). NORVI's own test sketch asks for up to four channels in one request (`CHUNK_SIZE 4`), so `TC_CHUNK 4` should also work; it was not tested here.

If the Serial Monitor shows `FAULT 65535` on every channel, set `SHOW_RAW true` in the sketch, upload again and send the `RAW CHn:` lines to NORVI support or open an issue in this repository.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-TC4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-TC4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |
| `flow-editor.png`, `dashboard.png` | Screenshots of the flow and the dashboard |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor tc4.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard tc4.png" width="1000" alt="My image">

## Hardware

1. Connect the X-TC4 to the NORVI X1 and set its DIP switches. All OFF gives the I2C address **0x18**, which is what the sketch expects (`TC_ADDR`). If you use another address, set `TC_ADDR` to the same value. Note that the address table in the NORVI documentation skips 0x15, so check your DIP position against that table.
2. Connect **K-type** thermocouples only: positive lead to `TCn+`, negative lead to `TCn-`. A reversed thermocouple reads wrongly. Use K-type thermocouple wire or K-type extension cable if you extend the leads. Unused channels can stay unconnected; they show a fault status.
3. The module is powered through the expansion bus. Connect the 24 V supply to the X1 and the Ethernet cable.
4. Flash the firmware (next section). The X1 then runs a Modbus TCP server on port 502, unit ID 1.

Never apply an external voltage to the inputs, and do not connect RTDs, thermistors, 0-10 V or 4-20 mA signals to this module.

## Firmware

The X1 reads the X-TC4 over I2C and publishes the values as Modbus registers. Flash `NORVI X-TC4 - PROGRAM.ino` as described in the [Firmware section of the main README](../README.md#firmware). Settings at the top of the sketch:

| Setting | Default | Meaning |
|---|---|---|
| `TC_ADDR` | `0x18` | I2C address of the X-TC4 (DIP switches) |
| `TC_CHUNK` | `1` | Channels requested per I2C read. 1 is the tested value; NORVI's own test sketch reads 4 at a time, so up to 4 should work |
| `SHOW_RAW` | `false` | `true` prints the raw bytes of every channel (for troubleshooting) |
| `POLL_MS` | `1000` | Time between module reads in ms. Lower it (for example 250) for faster fault detection; the flow still polls Modbus once per second |
| `USE_DHCP` | `true` | `true` = IP address from your router. For a fixed address set `false` and edit `staticIp`, `gatewayIp`, `subnetMask` and `dnsIp` |

Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)).

## Import and settings

Import `NORVI X-TC4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read TC4**, click the pencil icon next to **Server** and change **Host** (default placeholder `192.168.1.100`), **Port** and **Unit-Id** to match your NORVI X. This is the only place these settings are used.

## Dashboard

Open the dashboard at `http://<node-red-host>:1880/dashboard/tc4` (for example `http://localhost:1880/dashboard/tc4`).

| Widget | What it shows |
|---|---|
| Sensor status | Status of each channel: OK, NO COMM, or a fault code |
| CH1–CH4 Temperature gauges | Temperature in °C (-50 to 1100). Green up to 700, yellow to 1000, red above. A channel with a fault parks its needle at -50 |
| Temperature chart | History of the valid channel readings (last 10 minutes) |
| Connection | ONLINE while the module heartbeat is changing, OFFLINE if it stops for more than 5 seconds |
| TC4 Table | Temperature (°C) and status for each channel |

The flow polls the module once per second. A K-type thermocouple reacts to temperature changes more slowly than the dashboard updates; the speed depends on the sensor. After a thermocouple is unplugged, the X-TC4 can take several seconds to report the fault (see Known behaviour above).

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (input registers), start address 0, quantity 9, poll every 1 s. Function code 3 returns the same registers.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Temperature CH1–CH4 | Input register | 0–3 | 4 | Signed 16-bit | ÷ 10 → °C | Values above 32767 are negative (value − 65536). -32768 means invalid channel |
| Fault code CH1–CH4 | Input register | 4–7 | 4 | Unsigned 16-bit | none | 0 = OK, 65535 = X-TC4 not answering over I2C or the reply was not valid, other values = fault code reported by the X-TC4 (a channel with no thermocouple reports fault code 1) |
| Heartbeat | Input register | 8 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s) while the X1 is running. The flow shows OFFLINE if it does not change for 5 s |

## Troubleshooting

**Values are wrong or show NO COMM / FAULT**
- Check the thermocouple polarity (`TCn+` / `TCn-`) and that the sensor is K-type. A channel with no thermocouple shows `FAULT 1`.
- A removed thermocouple keeps its old reading for several seconds before the fault shows. This is expected with the current module (see Known behaviour near the top).
- `NO COMM` on all channels: check that the module is seated on the expansion bus, that `TC_ADDR` matches the DIP switches, and that the 24 V supply can carry the X1 and the modules. Set `SHOW_RAW true` to see the bytes the module returns.
- Noisy readings: keep thermocouple wiring away from AC, relay and motor wiring. For long runs use shielded thermocouple cable and ground the shield at one end only.
- Confirm the register addresses are zero-based in your Modbus tool. Temperatures are shown as value ÷ 10; compare with a reference thermometer.

**Temperature range.** The NORVI datasheet gives 0 °C to +1024 °C. The user guide also lists -200 °C in its specification table, but the MAX6675 converter used by the module is specified from 0 °C to +1023.75 °C, so do not rely on readings below 0 °C.

For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-TC4 - JSON.json` on a real NORVI X1 + X-TC4.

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
| 1.0 | Flash firmware, open Serial Monitor (115200) | Prints the IP address and HB lines with temperatures | PASS / FAIL | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | PASS / FAIL | |
| 1.2 | Set IP in the Modbus client, Deploy | Modbus client shows connected | PASS / FAIL | |
| 1.3 | Modbus test tool: read 9 input registers from address 0 | Values match the dashboard | PASS / FAIL | |
| 1.4 | Dashboard opens at `/dashboard/tc4` | All widgets visible | PASS / FAIL | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | PASS / FAIL | |
| 1.6 | Serial Monitor shows no `FAULT 65535` on a channel with a thermocouple | The module answers and the CRC matches | PASS / FAIL | If not: send the `SHOW_RAW` lines |

### 2. Readings

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | CH1 reading vs reference thermometer at room temperature | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.2 | CH2 reading vs reference thermometer | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.3 | CH3 reading vs reference thermometer | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.4 | CH4 reading vs reference thermometer | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.5 | Ice water (about 0 °C) | Reads close to 0 °C, never a large negative value | PASS / FAIL | |
| 2.6 | Hot water or a heat source (about 100 °C) | Matches the reference thermometer | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.7 | Temperature change (warm the sensor) | Gauge, table and chart update within ~1 s of the sensor reacting | PASS / FAIL | |
| 2.8 | Thermocouple connected the wrong way round | Reading is wrong or falls instead of rising (polarity matters) | PASS / FAIL | |

### 3. Fault handling

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Disconnect one thermocouple | That channel shows a fault status (FAULT 1) after a few seconds, gauge parks at -50, others unaffected | PASS / FAIL | Status shown: ___, delay: ___ s |
| 3.2 | Reconnect the thermocouple | Channel returns to OK and reads normally | PASS / FAIL | |
| 3.3 | Channel with no thermocouple fitted | Shows fault status, no wrong temperature | PASS / FAIL | |

### 4. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | PASS / FAIL | |
| 4.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, no manual action | PASS / FAIL | Recovery time: |
| 4.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself | PASS / FAIL | Recovery time: |
| 4.4 | Restart Node-RED | Flow starts and dashboard works again | PASS / FAIL | |

### 5. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 5.1 | Run for at least 3 hours | No freezing, no errors in the Node-RED log | PASS / FAIL | Duration: |
| 5.2 | Check the debug sidebar / log after the run | No repeated errors or timeouts | PASS / FAIL | |


