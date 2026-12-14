# NORVI X Node-RED Modbus Dashboard

Ready-to-import Node-RED flows that read (and, for the output modules, control) NORVI X expansion modules over **Modbus TCP** and show the values on a **Node-RED Dashboard 2.0** HMI page. Import a flow, set the IP address of your NORVI X, and the dashboard works.

## Repository structure

```
NORVI-X-NodeRED-Modbus-Dashboard/
├── README.md          this file: overview and the steps common to all modules
├── NORVI X-RTD4/
│     README.md
│     NORVI X-RTD4 - JSON.json
│     NORVI X-RTD4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-DI4/
│     README.md
│     NORVI X-DI4 - JSON.json
│     NORVI X-DI4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-Q4/
│     README.md
│     NORVI X-Q4 - JSON.json
│     NORVI X-Q4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-DI16/
│     README.md
│     NORVI X-DI16 - JSON.json
│     NORVI X-DI16 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-DA8/
│     README.md
│     NORVI X-DA8 - JSON.json
│     NORVI X-DA8 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-Q8/
│     README.md
│     NORVI X-Q8 - JSON.json
│     NORVI X-Q8 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-Q16/
│     README.md
│     NORVI X-Q16 - JSON.json
│     NORVI X-Q16 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-R8/
│     README.md
│     NORVI X-R8 - JSON.json
│     NORVI X-R8 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-R4/
│     README.md
│     NORVI X-R4 - JSON.json
│     NORVI X-R4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-AI4/
│     README.md
│     NORVI X-AI4 - JSON.json
│     NORVI X-AI4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-AQ4/
│     README.md
│     NORVI X-AQ4 - JSON.json
│     NORVI X-AQ4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-AV4/
│     README.md
│     NORVI X-AV4 - JSON.json
│     NORVI X-AV4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-T4/
│     README.md
│     NORVI X-T4 - JSON.json
│     NORVI X-T4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-TC4/
│     README.md
│     NORVI X-TC4 - JSON.json
│     NORVI X-TC4 - PROGRAM.ino
│     flow-editor.png
│     dashboard.png
├── NORVI X-MX4-CI/
│     README.md
│     NORVI X-MX4-CI - JSON.json
│     NORVI X-MX4-CI - PROGRAM.ino
└── NORVI X-UART-IO/
      README.md
      NORVI X-UART-IO - JSON.json
      NORVI X-UART-IO - PROGRAM.ino
```

Open the folder of your module. It has everything you need for that module: its own README (hardware, firmware settings, dashboard, register map, troubleshooting, test checklist and screenshots), the Node-RED flow (`JSON`), the X1 firmware (`PROGRAM.ino`) and the two screenshots. Flash only the sketch for the module you use.

## Supported modules

| Folder | Module | What it shows |
|---|---|---|
| [NORVI X-RTD4](./NORVI%20X-RTD4/) | RTD4 (4-channel RTD temperature) | 4 temperature gauges, history chart, channel table (temperature, resistance, status), online/offline indicator |
| [NORVI X-DI4](./NORVI%20X-DI4/) | X-DI4 (4 isolated digital inputs) | 4 ON/OFF indicators, state history chart, input table, online/offline indicator |
| [NORVI X-Q4](./NORVI%20X-Q4/) | X-Q4 (4 transistor outputs) | 4 output switches, All OFF button, output state indicators, output table, online/offline indicator |
| [NORVI X-DI16](./NORVI%20X-DI16/) | X-DI16 (16 isolated 24 V DC digital inputs) | 16 ON/OFF indicators, state history chart, input table, X-DI16 module status, online/offline indicator |
| [NORVI X-DA8](./NORVI%20X-DA8/) | X-DA8 (8 isolated 110/230 V AC digital inputs) | 8 ON/OFF indicators, state history chart, input table, X-DA8 module status, online/offline indicator |
| [NORVI X-Q8](./NORVI%20X-Q8/) | X-Q8 (8 transistor outputs, 24 V, 0.5 A each) | 8 output switches, All OFF button, output state indicators, output table, X-Q8 module status, online/offline indicator |
| [NORVI X-Q16](./NORVI%20X-Q16/) | X-Q16 (16 transistor outputs, 24 V, 0.5 A each) | 16 output switches, All OFF button, output state indicators, output table, X-Q16 module status, online/offline indicator |
| [NORVI X-R8](./NORVI%20X-R8/) | X-R8 (8 relay outputs, SPST NO, 5 A, 250 V AC / 30 V DC) | 8 relay switches, All OFF button, relay state indicators, relay table, X-R8 module status, online/offline indicator |
| [NORVI X-R4](./NORVI%20X-R4/) | X-R4 (4 relay outputs) | 4 relay switches, All OFF button, relay state indicators, relay table, X-R4 module status, online/offline indicator |
| [NORVI X-AI4](./NORVI%20X-AI4/) | X-AI4 (4 current-loop inputs, 4-20 mA / 0-20 mA) | 4 current gauges (mA), history chart, channel table (mA, % of span, ADC count, status), online/offline indicator |
| [NORVI X-AQ4](./NORVI%20X-AQ4/) | X-AQ4 (4 analog outputs, 0-10 V; 4-20 mA per channel is a setting) | 4 output sliders (V), 4 ON/OFF switches, All outputs OFF button, output indicators, output table, X-AQ4 module status, online/offline indicator |
| [NORVI X-AV4](./NORVI%20X-AV4/) | X-AV4 (4 analog voltage inputs, 0-10 V) | 4 voltage gauges (V), history chart, channel table (V, % of span, ADC count, status), online/offline indicator |
| [NORVI X-T4](./NORVI%20X-T4/) | X-T4 (4 thermistor inputs, 10 kΩ NTC) | 4 temperature gauges (°C), history chart, channel table (temperature, resistance, ADC voltage, status), online/offline indicator |
| [NORVI X-TC4](./NORVI%20X-TC4/) | X-TC4 (4 K-type thermocouple inputs, 0 to about 1024 °C) | 4 temperature gauges (°C), history chart, channel table (temperature, status), online/offline indicator |
| [NORVI X-MX4-CI](./NORVI%20X-MX4-CI/) | X-MX4-CI (4 isolated 24 V DC digital inputs, 4 transistor outputs 24 V / 0.5 A, 4 current inputs 4-20 mA / 0-20 mA) | 4 input indicators, 4 output switches, All OFF button, 4 current gauges (mA), history chart, channel table, module status, online/offline indicator |
| [NORVI X-UART-IO](./NORVI%20X-UART-IO/) | X-UART-IO (1 RS485, 1 RS232 and 2 TTL UART ports on shared terminals) | Text received on each port exactly as sent, log of the last 15 messages per port, 2 port-mode switches (RS485 / UART1 and RS232 / UART2), port table, X-UART-IO mux status, online/offline indicator |

## Quick start: what you must change

Only two things need your input. Everything else works as shipped.

1. **In the sketch (Arduino IDE):** nothing is required for a normal network. With `USE_DHCP true` (the default) the X1 gets its IP address from your router.
   - RTD4 sketch only: set `RTD_TYPE` (0 = PT100, 1 = PT1000) to match the DIP switch on the X-RTD4.
   - Only if you want a fixed IP: set `USE_DHCP false` and edit `staticIp`, `gatewayIp`, `subnetMask` and `dnsIp`.
2. **In Node-RED:** enter the X1's IP address in the Modbus client.

**How to find the X1's IP address.** Flash the sketch, open the Serial Monitor (**Tools → Serial Monitor**, baud **115200**) and press the X1 reset button if the screen is empty. Look for this line:

```
Modbus TCP server at 192.168.1.100:502  unit ID 1
```

The number before `:502` is the IP address (here `192.168.1.100`). The X1 must have its Ethernet cable connected before it starts. If DHCP is on, the address can change after a reboot or a router restart, so check it again if the dashboard shows OFFLINE. A fixed IP avoids this.

**Where to enter it in Node-RED.** Import the flow, double-click the **Read** node (Read RTD4, Read DI4, Read DI16, Read DA8, Read Q4, Read Q8, Read Q16, Read R4, Read R8, Read AI4, Read AQ4, Read AV4, Read T4, Read TC4, Read MX4-CI or Read UART-IO), click the pencil icon next to **Server**, and set:

| Field | Value |
|---|---|
| Host | the IP from the Serial Monitor (the flow ships with the placeholder `192.168.1.100`) |
| Port | `502` (leave as is) |
| Unit-Id | `1` (leave as is) |

Then click **Update**, **Done** and **Deploy**. The Read node must show a green "active" status. This is the only place the IP is set. The Unit-Id field on the Read node itself stays empty.

If you use more than one module, flash only one sketch on a given X1 at a time, and use the matching flow. Disable the other flows' tabs in Node-RED so two flows do not poll the same X1.

## Requirements

**Hardware**
- NORVI X1 controller (CPU-ESPS3-X1) with the X-RTD4 expansion module and RTD sensors (PT100 or PT1000), the X-DI4 and X-DI16 expansion modules and 24 V field signals, the X-DA8 expansion module and 110/230 V AC field signals, the X-Q4 expansion module with a 24 V load and supply, the X-Q8 expansion module with 24 V loads (0.5 A per channel) and supply, the X-Q16 expansion module with 24 V loads (0.5 A per channel, 8 A in total) and supply, the X-R4 and X-R8 expansion modules with a load and field supply within the relay rating, the X-AI4 expansion module with 4-20 mA / 0-20 mA transmitters, the X-AQ4 expansion module with a 0-10 V / 4-20 mA actuator or a meter, the X-AV4 expansion module with 0-10 V signals, the X-T4 expansion module with 10 kΩ NTC thermistors, the X-TC4 expansion module with K-type thermocouples, the X-MX4-CI expansion module with 24 V digital signals, a 24 V load (0.5 A per channel) and 4-20 mA / 0-20 mA transmitters, or the X-UART-IO expansion module with an RS485, RS232 or TTL UART device that sends data
- 24 V DC power supply
- Ethernet cable and a PC (or Raspberry Pi / gateway) on the same network

**Software**
- Node.js: v24.23.0 (npm 11.21.3)
- Node-RED: v5.0.10
- Arduino IDE (to flash the X1): 2.3.10, with the ESP32 board package (esp32 by Espressif) 3.3.7 and the `Ethernet` library 2.0.2
- Palette nodes:
  - `node-red-contrib-modbus` 5.62.1
  - `@flowfuse/node-red-dashboard` 1.37.0 (Dashboard 2.0)

## Firmware

Each module has its own sketch in its folder (for example `NORVI X-RTD4/NORVI X-RTD4 - PROGRAM.ino`). The X1 reads the expansion module and publishes the values as Modbus registers. Flash only the sketch of the module you use.

1. Open the module's `PROGRAM.ino` file in the Arduino IDE with the ESP32 board package installed, and install the `Ethernet` library. The IDE asks to move the sketch into a folder of the same name: click **OK**. If the IDE does not accept the name (it contains spaces), copy the code into a new sketch or remove the spaces from the file name. Select the board **ESP32S3 Dev Module** with these settings:

   | Setting | Value |
   |---|---|
   | USB CDC On Boot | Enabled |
   | USB Mode | Hardware CDC and JTAG |
   | CPU Frequency | 240 MHz |
   | Flash Size / Mode | 16 MB / QIO |
   | PSRAM | Enabled |
   | Partition Scheme | Minimal SPIFFS |
   | Upload Speed | 115200 |
2. Check the settings at the top of the sketch. They are listed in the README of the module. With `USE_DHCP true` the X1 takes an IP address from your router. For a fixed address set it to `false` and edit `staticIp`, `gatewayIp` and `subnetMask`.
3. Upload the sketch and open the Serial Monitor at 115200 baud. Note the line `Modbus TCP server at <IP>:502`. This is the IP you enter in Node-RED.

Some modules need a different PSRAM setting (for example the X-Q4, X-Q8, X-Q16, X-DI16 and X-UART-IO need **QSPI PSRAM**); this is noted in the README of the module.

## Installation

1. Install the palette nodes. In Node-RED open **menu → Manage palette → Install** and install:
   - `node-red-contrib-modbus`
   - `@flowfuse/node-red-dashboard`

   Or from the Node-RED user directory (usually `~/.node-red`):
   ```
   npm install node-red-contrib-modbus@5.62.1 @flowfuse/node-red-dashboard@1.37.0
   ```
   then restart Node-RED.
2. Import the flow: **menu → Import → select a file**, choose the `JSON` file from the folder of your module (for example `NORVI X-RTD4/NORVI X-RTD4 - JSON.json`), then **Import**.
3. Set the connection. Double-click the **Read** node of the module (for example **Read RTD4**), click the pencil icon next to **Server**, and change **Host** (default placeholder `192.168.1.100`), **Port** and **Unit-Id** to match your NORVI X. This is the only place these settings are used.
4. Click **Deploy**.

## Troubleshooting

**Connection shows OFFLINE**
- Check that the PC and the NORVI X are on the same network and that the IP in the Modbus client node is correct.
- Check the X1 Serial Monitor (115200 baud) for its IP address and the `HB` heartbeat lines.
- Test the unit with a Modbus tool (for example Modbus Poll): read the registers of your module from address 0, unit ID 1 (the register map is in the README of the module).
- Check that nothing else is blocking port 502 (firewall) or already connected to the unit.

**"Missing node types" or red/orange triangles after import**
- Install both palette nodes (see Installation) and restart Node-RED, then import again.

**Dashboard page not found**
- Make sure `@flowfuse/node-red-dashboard` (Dashboard 2.0) is installed, not the classic `node-red-dashboard`, and that you clicked Deploy.

Problems with one module (wrong values, nothing switches, module not found) are covered in the Troubleshooting section of that module's README.

## Links

- NORVI product page: https://norvi.io/
- Datasheets: [NORVI X CPU-ESPS3-X1](https://norvi.io/docs/norvi-x-cpu-esps3-x1-datasheet/), [NORVI X-DI4](https://norvi.io/docs/norvi-x-di4-datasheet/), [NORVI X-DI16](https://norvi.io/docs/norvi-x-di16-datasheet/), [NORVI X-DA8](https://norvi.io/docs/norvi-x-da8-datasheet/), [NORVI X-Q4](https://norvi.io/docs/norvi-x-q4-datasheet/), [NORVI X-Q8](https://norvi.io/docs/norvi-x-q8-datasheet/), [NORVI X-Q16](https://norvi.io/docs/norvi-x-q16-datasheet/), [NORVI X-R4](https://norvi.io/docs/norvi-x-r4-datasheet/), [NORVI X-R8](https://norvi.io/docs/norvi-x-r8-datasheeet/), [NORVI X-AI4](https://norvi.io/docs/norvi-x-ai4-datasheet/), [NORVI X-AQ4](https://norvi.io/docs/norvi-x-aq4-datasheet/), [NORVI X-AV4](https://norvi.io/docs/norvi-x-av4-datasheet/), [NORVI X-T4](https://norvi.io/docs/norvi-x-t4-datasheet/), [NORVI X-TC4](https://norvi.io/docs/norvi-x-tc4-datasheet/), [NORVI X-MX4-CI](https://norvi.io/docs/norvi-x-mx4-ci-datasheet/), [NORVI X-UART-IO](https://norvi.io/docs/norvi-x-uartio-datasheet/)
- Firmware examples: https://github.com/NORVIControllers/NORVI-X-Version02
- Contact: support@norvi.io
