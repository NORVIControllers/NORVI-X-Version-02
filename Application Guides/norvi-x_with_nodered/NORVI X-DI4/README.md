# NORVI X-DI4 – 4 isolated digital inputs

Node-RED flow and NORVI X1 firmware for the X-DI4 (4 isolated digital inputs). The dashboard shows: 4 ON/OFF indicators, state history chart, input table, online/offline indicator.



## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-DI4 - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-DI4 - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |

## Results

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard2.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor2.png" width="1000" alt="My image">

## Hardware

Seat the X-DI4 on the expansion bus of the X1 with the power off. Wire each field signal to IN1–IN4 and the signal return to DCOM. An input reads ON above 15 V DC and OFF below 5 V DC (0–30 V DC range). The X-DI4 uses IO5, IO6, IO7 and IO10 and cannot be combined with the X-UART-IO module.

## Firmware

The X1 reads the four inputs and publishes them as Modbus registers. Flash it the same way as the RTD4 sketch (same board and settings, see the [Firmware section of the main README](../README.md#firmware)), then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The only setting you may change is `ACTIVE_LEVEL`, and only if the ON/OFF states read inverted. `ACTIVE_LEVEL` in the sketch is `LOW`, which is correct for the X-DI4. The Serial Monitor prints `HB n | IN1 ON | IN2 OFF ...` once per second.

## Import and settings

Import `NORVI X-DI4 - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read DI4**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)).

## Dashboard

Open `http://<node-red-host>:1880/dashboard/di4`.

| Widget | What it shows |
|---|---|
| Input status | One line with the state of IN1–IN4 |
| Input indicators | One indicator per input: green = ON (above 15 V), grey = OFF (below 5 V) |
| Input state history | Step chart of each input over the last 10 minutes (1 = ON, 0 = OFF) |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| DI4 Table | Input, GPIO, state and voltage level |

The X-DI4 is a digital module. It reports ON or OFF only and cannot measure the actual voltage. For a measured voltage use an analog input module such as the X-AV4.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (input registers), start address 0, quantity 6, poll every 1 s.
Inputs: IN1 = IO5, IN2 = IO6, IN3 = IO7, IN4 = IO10.

| Function | Register type | Address | Count | Data type | Scaling | Notes |
|---|---|---|---|---|---|---|
| Input state IN1–IN4 | Input register | 0–3 | 4 | Unsigned 16-bit | none | 1 = ON (above 15 V), 0 = OFF (below 5 V) |
| Input bitmask | Input register | 4 | 1 | Unsigned 16-bit | none | bit 0 = IN1 ... bit 3 = IN4 |
| Heartbeat | Input register | 5 | 1 | Unsigned 16-bit | none | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |

## Troubleshooting

If every input shows the opposite state, change `ACTIVE_LEVEL` in the sketch to `HIGH`. If an input stays OFF, check that the signal is above 15 V and that its return is on DCOM. The inputs have no debounce, which is fine for ON/OFF display.

## Test checklist

Test the flow `NORVI X-DI4 - JSON.json` on a real NORVI X1 + X-DI4.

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
| 1.0 | Flash firmware, open Serial Monitor (115200) | Prints the IP address and HB lines with IN1..IN4 OFF | PASS | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | PASS | |
| 1.2 | Set IP in the Modbus client, Deploy | Modbus client shows connected | PASS | |
| 1.3 | Modbus test tool: read 6 input registers from address 0 | Values match the dashboard | PASS | |
| 1.4 | Dashboard opens at `/dashboard/di4` | All widgets visible | PASS | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | PASS | |

### 2. Inputs

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Apply 24 V to IN1 (return on DCOM) | IN1 shows ON, green; Serial Monitor shows IN1 ON | PASS | |
| 2.2 | Remove the signal from IN1 | IN1 shows OFF, grey | PASS | |
| 2.3 | Repeat for IN2 | Only IN2 changes | PASS | |
| 2.4 | Repeat for IN3 | Only IN3 changes | PASS | |
| 2.5 | Repeat for IN4 | Only IN4 changes | PASS | |
| 2.6 | All four inputs ON together | All four show ON, bitmask register 4 = 15 | PASS | |
| 2.7 | Module LED for each input | LED lights while the input is ON | PASS | |
| 2.8 | Toggle an input | Indicator, status line, table and chart update within ~1 s | PASS | |

### 3. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | PASS | |
| 3.2 | Plug Ethernet back in | Connection returns to ONLINE by itself, no manual action | PASS | Recovery time: |
| 3.3 | Power-cycle the NORVI X1 | Dashboard recovers by itself | PASS | Recovery time: |
| 3.4 | Restart Node-RED | Flow starts and dashboard works again | PASS | |

### 4. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Run for at least 3 hours | No freezing, no errors in the Node-RED log | PASS | Duration: |
| 4.2 | Check the debug sidebar / log after the run | No repeated errors or timeouts | PASS | |

### Summary

Overall result: PASS

Issues found and fixes made:
