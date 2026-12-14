# NORVI X-UART-IO – RS485, RS232 and UART raw receive

Node-RED flow and NORVI X1 firmware for the X-UART-IO (1 RS485 port, 1 RS232 port and 2 TTL UART ports on shared terminals). The X1 listens on two serial ports and publishes everything it receives as Modbus registers. The dashboard shows: the text received on each port exactly as it was sent, a log of the last 15 messages per port, two switches that select the interface of each port, a port table, module status and an online/offline indicator.

**Status: tested on hardware for RS485 receive.** On a real NORVI X1 + X-UART-IO the mux was found, the dashboard showed ONLINE, and text sent to the RS485 terminals appeared on the dashboard exactly as sent once the sender used the same baud rate as the sketch (9600, 8N1). The rest of the test checklist below (RS232, UART1, UART2, the mode switches, recovery and the long run) is still open. The sketch and the flow follow the X-UART-IO user guide and datasheet (mux chip, mux bits, pins and terminals all match), and the function nodes of the flow were run in Node.js.

The module is a communication module, not an I/O module. This flow **receives** data. The only values it writes to the X1 are the two port-mode registers (which interface is live on each port). It does not send data on RS485 or RS232, see the note under Firmware. To use it with your own device you must set its serial settings in the sketch, see "Using it with your own device".

## Files in this folder

| File | What it is |
|---|---|
| `README.md` | This file |
| `NORVI X-UART-IO - JSON.json` | The Node-RED flow. Import it in Node-RED (see the main README, Installation) |
| `NORVI X-UART-IO - PROGRAM.ino` | The NORVI X1 firmware (Arduino sketch). The Arduino IDE asks to move the sketch into a folder of the same name when you open it: click OK (see the main README, Firmware) |
| `flow-editor.png`, `dashboard.png` | Screenshots of the flow and the dashboard |

## Screenshots

**Flow in the Node-RED editor**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/flow-editor uart-io.png" width="1000" alt="My image">

**Dashboard**

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/dashboard uart-io.png" width="1000" alt="My image">

## Hardware

Seat the X-UART-IO on the expansion bus of the X1 with the power off. The module takes its 24 V from the expansion port (40 mA) and needs no separate supply. It has no DIP switches: the interface of each port is selected by firmware.

The module has two pairs of ports that share the same X1 pins, so only one port of each pair is live at a time. The choice is made with two lines of the X1's PCA9539 I2C expander (address 0x75, SDA = IO8, SCL = IO9):

| Port | Terminals | X1 pins | Select line | 0 (default) | 1 |
|---|---|---|---|---|---|
| A | 1-2 / 5-6 | RX IO5, TX IO6 | P1_3 | RS485 (terminals 1 A, 2 B) | UART1 (terminals 5 RX, 6 TX) |
| B | 3-4 / 7-8 | RX IO7, TX IO10 | P1_4 | RS232 (terminals 3 RX, 4 TX) | UART2 (terminals 7 RX, 8 TX) |

Terminal 9 is GND. Connect the GND of the field device to it.

- **RS485:** connect the device's A and B lines to terminals 1 and 2. Use twisted-pair, shielded cable and a termination resistor on long runs.
- **RS232:** cross the lines: device TX to terminal 3 (RX), device RX to terminal 4 (TX).
- **UART1 and UART2:** TTL level (3.3 V). Use them only for MCU-to-MCU or TTL peripherals. Do not connect RS232 or RS485 levels to terminals 5-8.

Do not connect or disconnect the module while the system is powered.

## Firmware

Flash it as described in the [Firmware section of the main README](../README.md#firmware). The X-UART-IO user guide uses these Tools settings: USB CDC On Boot **Enabled**, Flash Size **16MB (128Mb)**, PSRAM **QSPI PSRAM**. Then read the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)); it also prints whether the module's mux chip was found. Settings you may change at the top of the sketch:

| Setting | Default | Meaning |
|---|---|---|
| `USE_DHCP` | `true` | `false` = use `staticIp`, `gatewayIp`, `subnetMask` and `dnsIp` |
| `RS485_BAUD`, `UART1_BAUD` | `9600` | Baud rate of port A in RS485 or UART1 mode |
| `RS232_BAUD`, `UART2_BAUD` | `9600` | Baud rate of port B in RS232 or UART2 mode |
| `RAW_FORMAT` | `SERIAL_8N1` | Data bits, parity and stop bits of both ports, for example `SERIAL_8E1` |
| `RAW_GAP_MS` | `30` | Silence in milliseconds that ends a message |
| `TEST_TX_MS` | `0` (off) | If above 0, the X1 sends `NORVI-TEST n` every this many milliseconds on port B, and on port A when it is UART1. For loopback tests |

**Receive only.** The user guide shows no direction control (DE/RE) pin for the RS485 transceiver, so the sketch never transmits on RS485. RS232, UART1 and UART2 can transmit, but only the optional loopback test does so. Ask NORVI support (support@norvi.io) before adding RS485 transmit.

**What counts as one message.** A message is a burst of bytes that ends with a line feed (0x0A), after `RAW_GAP_MS` of silence, or when 64 bytes have been collected. Longer data arrives as several messages. Node-RED reads once per second, so if several messages arrive within one second the dashboard shows the last one. The Messages counter shows how many arrived.

The baud rate and format must match the device that sends. Wrong settings give garbled text, shown as dots.

## Using it with your own device

The X-UART-IO flow is a receiver. It shows whatever the connected device sends, and it does not know what the data means. Before the dashboard shows anything useful for your project, set up these things to match **your** device:

1. **Find the serial settings of your device** in its manual: baud rate, data bits, parity and stop bits (for example 9600, 8N1).
2. **Set them in the sketch.** Change `RS485_BAUD` (or `RS232_BAUD`, `UART1_BAUD`, `UART2_BAUD` for the other modes) and, if the device uses parity or 2 stop bits, `RAW_FORMAT`. Re-upload the sketch. If these do not match the device, the dashboard shows dots or garbage instead of text.
3. **Wire the device** to the terminals of the port you use (see Hardware), connect GND to terminal 9, and select the matching interface with the port switch on the dashboard.
4. **Check the dashboard.** The Port A or Port B view shows the text the device sent, and the Messages counter goes up with every message.

**The device must send on its own.** The X1 only listens. A sensor that sends a reading by itself (for example one line of text every second) works. A sensor that only answers when it is asked, such as a Modbus RTU sensor, does not work with this firmware, because the X1 never sends a request on RS485.

**Getting sensor values instead of text.** The dashboard shows the received text as it is. To turn it into numbers (for gauges or a chart), add a **function** node in Node-RED after **Decode UART-IO data** and read the value out of the text. For example, if the device sends `T=25.4 H=61.2` followed by a line end, this gives the two numbers:

```javascript
// msg.payload.portA.text holds the last message; CR and LF appear as the characters \r and \n
const clean = msg.payload.portA.text.replace(/\\r|\\n/g, "");
const m = clean.match(/T=([-\d.]+)\s+H=([-\d.]+)/);
if (!m) return null;                       // message not in the expected format
msg.payload = { temperature: parseFloat(m[1]), humidity: parseFloat(m[2]) };
return msg;
```

Change the pattern to match the text your device sends, then connect the output to a gauge, chart or text widget. Use `portB` instead of `portA` for data from port B. Because Node-RED reads once per second, a device that sends faster than once per second shows only its last message of each second.

## Import and settings

Import `NORVI X-UART-IO - JSON.json` as described in [Installation](../README.md#installation), then double-click **Read UART-IO**, click the pencil icon next to **Server** and set **Host** to the IP address from the Serial Monitor (see [Quick start](../README.md#quick-start-what-you-must-change)). The write nodes use the same client, so the IP is entered once.

## Dashboard

Open `http://<node-red-host>:1880/dashboard/uartio`.

| Widget | What it shows |
|---|---|
| Port A mode switch | OFF = RS485, ON = UART1 |
| Port B mode switch | OFF = RS232, ON = UART2 |
| Port A and Port B raw receive | The active interface, Messages (how many arrived) and Bytes (total received). Below: the last message **exactly as received**, and a log of the last 15 messages with time and length. Carriage return is shown as `\r`, line feed as `\n`, and any byte that is not printable text as a dot. No hex is shown |
| Connection | ONLINE while the heartbeat changes, OFFLINE if it stops for more than 5 seconds |
| X-UART-IO mux (I2C) | OK while the X1 can talk to the PCA9539 (0x75) and it holds the wanted setting, NOT RESPONDING otherwise |
| UART-IO Table | Per port: interface, terminals, messages and bytes received |

The switches follow the real mode, so they move by themselves if the mode is changed from another place (for example a Modbus tool). The first reading after a deploy only sets the starting point of the logs, so a message that arrived before the deploy is not logged. When the mux shows NOT RESPONDING the X1 is online but cannot reach the module: reseat it with the power off.

## Modbus registers

Modbus TCP, port 502, unit ID 1. All addresses are zero-based, as entered in the Node-RED Modbus Read node.

Read: function code 4 (or 3), start address 0, quantity 74, poll every 1 s.

Write: function code 6 (single register) or 16 (multiple registers), addresses 2-3 only.

The block is the same for function codes 3 and 4.

| Function | Register type | Address | Count | Data type | Access | Notes |
|---|---|---|---|---|---|---|
| Heartbeat | Holding / input register | 0 | 1 | Unsigned 16-bit | read only | +1 every poll cycle (1 s). The flow shows OFFLINE if it does not change for 5 s |
| X-UART-IO mux status | Holding / input register | 1 | 1 | Unsigned 16-bit | read only | 1 = the PCA9539 (0x75) answers and P1_3 / P1_4 hold the wanted values, 0 = not answering |
| Port A mode | Holding / input register | 2 | 1 | Unsigned 16-bit | read / write | 0 = RS485 (P1_3 = 0), 1 = UART1 (P1_3 = 1). Any other value is rejected with exception 3 |
| Port B mode | Holding / input register | 3 | 1 | Unsigned 16-bit | read / write | 0 = RS232 (P1_4 = 0), 1 = UART2 (P1_4 = 1). Any other value is rejected with exception 3 |
| Port A: sequence | Holding / input register | 4 | 1 | Unsigned 16-bit | read only | +1 for every message received on port A (wraps at 65535) |
| Port A: length | Holding / input register | 5 | 1 | Unsigned 16-bit | read only | Bytes in the last message, 0-64 |
| Port A: total bytes | Holding / input register | 6 | 1 | Unsigned 16-bit | read only | Bytes received since start (wraps at 65535) |
| Port A: data | Holding / input register | 7-38 | 32 | Unsigned 16-bit | read only | Last message, 2 bytes per register, first byte in the high byte. Unused bytes are 0 |
| Port B: sequence | Holding / input register | 39 | 1 | Unsigned 16-bit | read only | As register 4, for port B |
| Port B: length | Holding / input register | 40 | 1 | Unsigned 16-bit | read only | As register 5, for port B |
| Port B: total bytes | Holding / input register | 41 | 1 | Unsigned 16-bit | read only | As register 6, for port B |
| Port B: data | Holding / input register | 42-73 | 32 | Unsigned 16-bit | read only | As registers 7-38, for port B |

Writing any register outside 2-3 gives exception 2 (illegal data address). A write with an invalid value changes nothing, also when it is part of a multiple-register write. If the I2C write to the module fails, the answer is exception 4 (slave device failure) and the registers keep their old values. Changing a mode restarts that serial port and discards anything not yet published. After a power-up or reset both ports are in the default mode (RS485 and RS232).

## Troubleshooting

If the Serial Monitor says the mux was not found, power down, reseat the module on the expansion bus and check that the X1 has enough power headroom (see the user guide). If nothing is received: check the wiring (A and B not swapped, RX and TX crossed on RS232, GND connected), that the switch of the port is on the interface you wired (the label above the raw view shows it), and that the baud rate and `RAW_FORMAT` match the sender. Garbled text or dots means a wrong baud rate or format. If the dashboard shows nothing and says OFFLINE, the IP in the Modbus client is wrong or the X1 is not reachable (see the [main README](../README.md#troubleshooting)). If you changed the sketch and the Serial Monitor still prints old lines, the upload did not complete: check the COM port. If the module works for a moment and then stops when you use the other interface of a pair, remember that RS485 and UART1 (and RS232 and UART2) share the same pins, so only one of each pair works at a time.

## Test checklist

Test the flow `NORVI X-UART-IO - JSON.json` on a real NORVI X1 + X-UART-IO. All results below are still open.

Loopback tests: for RS232 connect terminal 3 to terminal 4, for UART1 terminal 5 to terminal 6, for UART2 terminal 7 to terminal 8 (jumper wires). RS485 has no loopback because the sketch does not transmit on it: use a USB-RS485 adapter and a terminal program on a PC, with the same baud rate and format.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| NORVI X1 firmware | |
| Sender used on RS485 / RS232 | |
| Node-RED version | |
| Node.js version | |
| node-red-contrib-modbus | |
| @flowfuse/node-red-dashboard | |

### 1. Setup

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 1.0 | Flash firmware (USB CDC On Boot = Enabled, Flash 16MB, PSRAM = QSPI PSRAM), open Serial Monitor (115200) | Prints "X-UART-IO mux (PCA9539 at I2C 0x75): found", the IP address, and HB lines with A RS485, B RS232 and mux OK | | IP: |
| 1.1 | Flow imports into a fresh Node-RED | No "missing node" messages, no orange triangles | | |
| 1.2 | Set IP in the Modbus client, Deploy | Read UART-IO shows green "active" | | |
| 1.3 | Modbus test tool: read 74 registers from address 0 | Values match the dashboard | | |
| 1.4 | Dashboard opens at `/dashboard/uartio` | All widgets visible, Connection ONLINE, mux OK | | |
| 1.5 | Layout on desktop and phone/tablet | Readable, nothing cut off | | |

### 2. Mode switches

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Open the dashboard with a freshly flashed X1 | Both switches OFF, labels show RS485 (terminals 1-2) and RS232 (terminals 3-4) | | |
| 2.2 | Switch Port A to UART1 | Label changes to UART1 (terminals 5-6), register 2 = 1, Serial Monitor HB line shows A UART1 | | |
| 2.3 | Switch Port B to UART2 | Label changes to UART2 (terminals 7-8), register 3 = 1 | | |
| 2.4 | Switch both back OFF | RS485 and RS232 again | | |
| 2.5 | Modbus tool: write 1 to holding register 2 | Dashboard switch A follows within ~1 s | | |
| 2.6 | Modbus tool: write 2 to holding register 2 | Exception 3 (illegal data value), mode unchanged | | |
| 2.7 | Modbus tool: write to register 0, 1 or 4 | Exception 2 (illegal data address) | | |
| 2.8 | Reload the dashboard page while a port is on UART | Switch shows the real state | | |

### 3. Raw receive

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Send `Hello` followed by Enter from a PC to RS485 (terminals 1-2, 9600 baud, 8N1) | Port A shows `Hello\r\n` (or `Hello\n`, as sent), Messages +1, Bytes +6 or 7, a log entry appears. The text is exactly what was sent | | |
| 3.2 | Send the same on RS232 (terminals 3-4, cross-connected) | Port B shows the same text | | |
| 3.3 | Send text without a line end | The message appears after a short pause (about 30 ms) | | |
| 3.4 | Send 100 characters in one go | Arrives as two messages (64 bytes, then the rest) | | |
| 3.5 | Send several lines within one second | Counters show all of them, the view shows the last one | | |
| 3.6 | Send non-text bytes | Shown as dots, length correct | | |
| 3.7 | Wrong baud rate on the sender | Garbled text (dots), as expected | | |
| 3.8 | Change `RAW_FORMAT` to `SERIAL_8E1` and send with even parity | Text arrives correctly | | |
| 3.9 | Loopback on RS232 with `TEST_TX_MS` = 2000 (jumper terminal 3 to 4) | `NORVI-TEST n` appears on port B every 2 s with n counting up | | |
| 3.10 | Switch Port B to UART2, jumper terminal 7 to 8 | Same test text arrives on port B | | |
| 3.11 | Switch Port A to UART1, jumper terminal 5 to 6 | Same test text arrives on port A | | |
| 3.12 | Check the log after more than 15 messages | Only the newest 15 are kept, newest first | | |

### 4. Recovery

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Unplug Ethernet from the NORVI X1 | Connection shows OFFLINE within ~5 s | | |
| 4.2 | Plug Ethernet back in | Connection returns to ONLINE by itself | | Recovery time: |
| 4.3 | Power-cycle the NORVI X1 with a port on UART | Both ports are back in RS485 / RS232 after boot, the switches move to OFF by themselves | | Recovery time: |
| 4.4 | Restart Node-RED | Flow starts, dashboard works again | | |
| 4.5 | Unplug Ethernet from the NORVI X1, then use a mode switch | The status under that Write node changes from green "active" and an error appears in the debug sidebar | | |
| 4.6 | Power down and remove the module, power up the X1 without it | Serial Monitor says NOT FOUND, mux shows NOT RESPONDING. Put the module back with the power off and power up: it returns to OK | | |

### 5. Stability

| # | Test | Expected | Result | Notes |
|---|---|---|---|---|
| 5.1 | Run for at least 3 hours with a sender that sends every second | No freezing, no errors in the Node-RED log, Messages keeps counting, mux stays OK | | Duration: |
| 5.2 | Check the Serial Monitor and the Node-RED log after the run | No repeated errors, timeouts or "mux setup lost" messages | | |


