# NORVI X-RTD4 – 4-channel RTD temperature module

Node-RED flow and NORVI X1 firmware for the RTD4 (4-channel RTD temperature). The dashboard shows: 4 temperature gauges, history chart, channel table (temperature, resistance, status), online/offline indicator.

The flow only reads the module over Modbus TCP.

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-RTD4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-RTD4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Results

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard5.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor5.png" width="1000" alt="My image">

## Hardware

1. Connect the X-RTD4 to the NORVI X1 and set its DIP switches (I2C address 0x3F with all switches OFF; PT100 or PT1000 to match `RTD_TYPE` in the firmware).
2. Connect the RTD sensors, the 24 V supply and the Ethernet cable.
3. Flash the firmware (next section). The X1 then runs a Modbus TCP server on port 502, unit ID 1.

## Firmware

The X1 reads the X-RTD4 over I2C and publishes the values as Modbus registers. Flash `NORVI X-RTD4 - PROGRAM.ino` as described in the [Firmware section of the main README](../README.md#firmware). Settings at the top of the sketch: `RTD_TYPE` (0 = PT100, 1 = PT1000, must match the DIP switch on the X-RTD4) and `USE_DHCP`. With `USE_DHCP true` the X1 takes an IP address from your router. For a fixed address set it to `false` and edit `staticIp`, `gatewayIp` and `subnetMask`. Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)).

## Import and settings

Import `NORVI X-RTD4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read RTD4**, click the pencil icon next to **Server** and change **Host** (default placeholder `192.168.1.100`), **Port** and **Unit-Id** to match your NORVI X. This is the only place these settings are used.

## Dashboard

Open the dashboard at `http://<node-red-host>:1880/dashboard/rtd4` (for example `http://localhost:1880/dashboard/rtd4`).

| Widget | What it shows |
|---|---|
| Sensor status | Status of each channel: OK, NO COMM, or a fault code |
| CH1–CH4 Temperature gauges | Temperature in °C (-50 to 150). Green up to 80, yellow to 120, red above. A channel with a fault parks its needle at -50 |
| Temperature chart | History of the valid channel readings (last 10 minutes) |
| Connection | ONLINE while the module heartbeat is changing, OFFLINE if it stops for more than 5 seconds |
| RTD4 Table | Temperature (°C), resistance (Ω) and status for each channel |

The flow polls the module once per second.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (input registers), start address 0, quantity 13, poll every 1 s.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Temperature CH1–CH4 | Input register | 0–3 | 4 | Signed 16-bit | ÷ 10 → °C | Values above 32767 are negative (value − 65536). -32768 means invalid channel |
| Resistance CH1–CH4 | Input register | 4–7 | 4 | Unsigned 16-bit | ÷ 10 → Ω | 65535 means invalid channel |
| Fault code CH1–CH4 | Input register | 8–11 | 4 | Unsigned 16-bit | none | 0 = OK, 65535 = X-RTD4 not answering over I2C, other values = fault code reported by the X-RTD4 (for example 168 with no sensor connected) |
| Heartbeat | Input register | 12 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s) while the X1 is running. The flow shows OFFLINE if it does not change for 5 s |

## Troubleshooting

**Values are wrong or show NO COMM / FAULT**
- Check the RTD sensor wiring on the module. A channel with no sensor shows a fault code (for example 168).
- Check that `RTD_TYPE` in the sketch matches the PT100 / PT1000 DIP switch.
- Confirm the register addresses are zero-based in your Modbus tool.
- Temperatures are shown as value ÷ 10; compare with a reference meter.

For connection problems see the Troubleshooting section of the [main README](../README.md#troubleshooting).

## Test checklist

Test the flow `NORVI X-RTD4 - JSON.json` on a real NORVI X1 + RTD4.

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
| 1.3 | Modbus test tool: read 13 input registers from address 0 | Values match the dashboard | PASS / FAIL | |
| 1.4 | Dashboard opens at `/dashboard/rtd4` | All widgets visible | PASS / FAIL | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | PASS / FAIL | |

### 2. Readings

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | CH1 reading vs reference meter | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.2 | CH2 reading vs reference meter | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.3 | CH3 reading vs reference meter | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.4 | CH4 reading vs reference meter | Within sensor tolerance | PASS / FAIL | Ref: ___ °C, shown: ___ °C |
| 2.5 | Resistance values vs a known resistor (e.g. 100 Ω) | Matches within tolerance | PASS / FAIL | |
| 2.6 | Temperature below 0 °C (ice water) | Negative value shown correctly | PASS / FAIL | |
| 2.7 | Temperature change (warm the sensor) | Gauge, table and chart update within ~1 s | PASS / FAIL | |

### 3. Fault handling

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Disconnect one sensor | That channel shows a fault status, gauge parks at -50, others unaffected | PASS / FAIL | Status shown: |
| 3.2 | Reconnect the sensor | Channel returns to OK and reads normally | PASS / FAIL | |
| 3.3 | Channel with no sensor fitted | Shows fault status, no wrong temperature | PASS / FAIL | |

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

### Summary

Overall result: PASS / FAIL

Issues found and fixes made:
