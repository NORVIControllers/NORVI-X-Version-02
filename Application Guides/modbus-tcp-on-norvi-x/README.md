# Modbus TCP Master and Slave on NORVI X (Ethernet)

Modbus TCP examples for the NORVI X modular industrial controller (ESP32-S3), using the on-board **W5500** Ethernet interface.

Modbus TCP carries Modbus read and write requests over TCP/IP, by default on **port 502**. The **master** (client) sends requests and the **slave** (server) answers them. The master example reads holding registers (FC03) and writes a single register (FC06). The slave example serves 100 registers to any Modbus TCP master.

---

## Compatible Hardware

| Item | Details |
|------|---------|
| CPU | NORVI X CPU module with Ethernet (CPU-ESPS3-X1 / X2 / X3) |
| Network | Ethernet switch or router, or a direct cable to the other device |
| Other device | Modbus TCP slave or master (energy meter, VFD, remote I/O, PLC), or a PC simulator such as Diagslave, ModbusPal or Modbus Poll / Slave |
| Programming | USB cable and Arduino IDE |
| Supply | 24 V DC (check the CPU datasheet) |

---

## Wiring Table

| Port | Function | Connection |
|------|----------|------------|
| RJ45 | Ethernet | Switch, router, or directly to the other Modbus TCP device |
| USB | Programming and Serial Monitor | PC |
| 24 V / 0 V | CPU supply | 24 V DC power supply |

**Notes**
- The master and the slave must be on the same subnet.
- Check that no firewall or VLAN blocks TCP port 502.

### Ethernet Pin Map

| Signal | GPIO |
|--------|------|
| SPI SCLK | 12 |
| SPI MISO | 13 |
| SPI MOSI | 11 |
| W5500 CS | 1 |
| Ethernet reset | 38 |

---

## Network Settings

| Parameter | Value |
|-----------|-------|
| Addressing | DHCP, with static fallback |
| Fallback IP | `192.168.1.50` |
| TCP port | 502 |
| Unit ID | 1 |

A static IP is recommended for installed systems, because an address change breaks polling.

> **Two NORVI X units without DHCP:** both examples fall back to `192.168.1.50`. Give one board a different IP and make sure each has a unique MAC address.

---

## Modbus TCP Master Example

The master:
1. Gets an IP address by DHCP, or uses the fallback IP.
2. Scans its subnet (`.1` to `.254`) on port 502 and uses the first device that accepts the connection.
3. Reads 4 holding registers from address 0 (FC03).
4. Writes an incrementing counter to register 10 (FC06).

> **Warning:** the scan may connect to any Modbus TCP device on the network and then write to its register 10. Run this example on an isolated test network. For real equipment, set the slave IP explicitly.

```cpp
readHoldingRegs(0, 4, regs);          // FC03: start address 0, 4 registers
writeSingleReg(10, counter++);        // FC06: write to register 10
```

---

## Modbus TCP Slave Example

The slave listens on port 502 with Unit ID 1 and provides 100 registers.

### Register Map

| Register | Value |
|----------|-------|
| 0 | Controller uptime in seconds, updated every second |
| 1 | 1000 (initial test value) |
| 2 | 2000 (initial test value) |
| 3 to 99 | Default value until written by a master |

### Supported Function Codes

| Function Code | Operation |
|---------------|-----------|
| FC03 (`0x03`) | Read Holding Registers |
| FC04 (`0x04`) | Read Input Registers |
| FC06 (`0x06`) | Write Single Register |
| FC16 (`0x10`) | Write Multiple Registers |

```cpp
EthernetServer server(502);
const uint8_t  unitId   = 1;
const uint16_t NUM_REGS = 100;
uint16_t regs[NUM_REGS];
```

---

## Required Libraries

| Library | Purpose |
|---------|---------|
| SPI | ESP32 core (bundled) |
| Ethernet (v2) | Driver for the W5500 Ethernet chip |

Install via **Sketch → Include Library → Manage Libraries**.

### Arduino IDE Board Settings

| Setting | Value |
|---------|-------|
| Board | ESP32S3 Dev Module |
| USB CDC On Boot | Enabled |
| Flash Size | 16MB (128Mb) |
| PSRAM | QSPI PSRAM |

---

## Quick Start

1. Connect the Ethernet cable and power the NORVI X with 24 V DC.
2. Connect the USB cable and select the board settings and COM port.
3. Upload the master or slave sketch.
4. Open the Serial Monitor at **115200 baud**.

### Test the Master

1. Set up a slave (device or simulator) on port 502 with Unit ID 1.
2. Set holding registers 0 to 3 to `100`, `200`, `300`, `400`.
3. Run the master sketch and check that register 10 on the slave counts up.

### Test the Slave

1. Note the IP address shown on the Serial Monitor.
2. Connect a Modbus TCP master to that IP, port 502, Unit ID 1.
3. Read holding registers 0 to 3.
4. Write a value to register 10 and check that it appears on the Serial Monitor.

---

## Expected Serial Output

Master:

```text
Slave found at: 192.168.1.100
Holding regs 0-3: 100 200 300 400
Wrote reg 10 = 0
Holding regs 0-3: 100 200 300 400
Wrote reg 10 = 1
```

Slave:

```text
Modbus TCP slave listening at 192.168.1.50:502 (Unit ID 1)
```

---

## File Contents

| File | Description |
|------|-------------|
| `Norvi-X_Modbus_TCP_Master/Norvi-X_Modbus_TCP_Master.ino` | Master sketch |
| `Norvi-X_Modbus_TCP_Slave/Norvi-X_Modbus_TCP_Slave.ino` | Slave sketch |
| `README.md` | This document |

---

## FAQ (9 Q&A)

**Q1. Why can't the master connect to the slave?**  
A. The IP is wrong, the devices are on different subnets, or port 502 is blocked. Ping the slave and check the firewall or VLAN.

**Q2. Why is there no response to requests?**  
A. The Unit ID is wrong, or the slave is not listening. Check that the Unit ID matches and the slave is powered and initialized.

**Q3. Why do the register values look wrong?**  
A. Byte or word order, or the register count, does not match the device (for example a 32-bit float). Check its register map.

**Q4. Why does polling stop after a while?**  
A. A device on DHCP may have received a new address. Assign static IPs.

**Q5. A write succeeds but nothing changes. Why?**  
A. The register address is wrong or the register is read-only. Check the device's Modbus map.

**Q6. The master connected to the wrong device. Why?**  
A. It uses the first device that answers on port 502. Set the slave IP explicitly.

**Q7. What happens if DHCP is not available?**  
A. The board uses `192.168.1.50`. Put your PC on the same subnet.

**Q8. Is Modbus TCP different from Modbus RTU?**  
A. The requests are the same. TCP sends them over Ethernet instead of a serial line.

**Q9. Can I use another Modbus TCP master or slave?**  
A. Yes. Use any device or simulator that supports the function codes above on port 502.

---

## References

- [NORVI-X-Version-02 GitHub](https://github.com/NORVIControllers/NORVI-X-Version-02)
- NORVI X CPU datasheet (norvi.io/docs)
- Application guide folder: `Application Guides/modbus_tcp_on_norvi_x`

---

*Last updated: 29 December 2026*
