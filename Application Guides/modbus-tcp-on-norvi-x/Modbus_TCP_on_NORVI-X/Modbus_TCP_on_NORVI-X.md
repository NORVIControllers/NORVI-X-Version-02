## NORVI X: Modbus TCP Master and Slave over Ethernet

Runs the NORVI X as a Modbus TCP **master** or **slave** through the on-board W5500 Ethernet controller, using the Arduino `Ethernet` library. Both programs request an IP address by DHCP and fall back to the static address `192.168.1.50` if DHCP fails. The **master** scans its local subnet for a device listening on port 502, then every 2 s reads 4 holding registers from address 0 (FC03) and writes an incrementing counter to register 10 (FC06). The **slave** serves 100 registers on port 502 with Unit ID 1, supports FC03, FC04, FC06 and FC16, keeps the uptime in seconds in register 0, and prints any new value of register 10. Results are shown on the Serial Monitor at 115200 baud.

## Hardware required
- CPU board: NORVI X-CPU-ESPS3-X1 (V2 N16R2)
- An Ethernet cable, and a network switch or router (or a direct link between the two devices)
- A second Modbus TCP device or a PC simulator: a slave to test the master program, or a master to test the slave program
- A USB cable for programming and the Serial Monitor
- A 24 V DC supply
- Wiring / pin map (from the firmware):

| Signal | GPIO |
|---|---|
| SPI MISO | 13 |
| SPI MOSI | 11 |
| SPI SCLK | 12 |
| W5500 CS | 1 |
| Ethernet port reset (PORT_RST) | 38 |

## Libraries required
| Library | Version |
|---|---|
| SPI (ESP32 core) | core-bundled |
| Ethernet (by Arduino) | 2.x |

**Arduino IDE Board/Tools settings:**
| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Upload Speed | 115200 |
| USB Mode | Hardware CDC and JTAG |
| USB CDC On Boot | Enabled |
| Upload Mode | UART0 / Hardware CDC |
| CPU Frequency | 240MHz (WiFi) |
| Flash Mode | QIO 80MHz |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
| Core Debug Level | None |
| PSRAM | QSPI PSRAM |

> **Important:** the master uses the first device that answers on port 502 and writes to its register 10. Test it on an isolated network. Also, both programs use the same MAC address and fallback IP, so change these on one board before connecting two NORVI X units together.

## Modbus TCP Master Program:
```cpp
// NORVI X-CPU-ESPS3-X1 -V2-N16R2  -  Modbus TCP MASTER test (W5500 Ethernet)
// Auto-finds a Modbus TCP slave on the local subnet, reads 4 holding
// registers (FC03), then writes one register (FC06).

#include <SPI.h>
#include <Ethernet.h>

#define ETH_CS 1
#define MISO   13
#define MOSI   11
#define SCLK   12

// ---- Network settings ----
byte mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED};
IPAddress localIP(192, 168, 1, 50);        // used only if DHCP fails
IPAddress slaveIP(0, 0, 0, 0);             // found automatically by scan
const uint16_t slavePort = 502;
const uint8_t  unitId    = 1;

EthernetClient client;
uint16_t transId = 0;

// Scan the local /24 subnet for a host listening on Modbus TCP port 502
bool findSlave() {
  IPAddress me = Ethernet.localIP();
  Serial.println("Scanning subnet for Modbus TCP slave...");
  client.setConnectionTimeout(200);            // ms per host

  for (int i = 1; i < 255; i++) {
    if (i == me[3]) continue;                  // skip ourselves
    IPAddress ip(me[0], me[1], me[2], i);
    if (client.connect(ip, slavePort)) {
      slaveIP = ip;
      Serial.print("Slave found at: ");
      Serial.println(slaveIP);
      return true;                             // connection stays open
    }
    client.stop();
  }
  Serial.println("No slave found");
  return false;
}

// Send a request and read the response. Returns response length, 0 on error.
int modbusTransaction(uint8_t *req, int reqLen, uint8_t *resp, int respMax) {
  if (!client.connected()) {
    client.stop();
    if (!client.connect(slaveIP, slavePort)) {
      Serial.println("Connect to slave failed, re-scanning");
      findSlave();
      return 0;
    }
  }
  while (client.available()) client.read();   // flush old data

  client.write(req, reqLen);

  unsigned long t = millis();
  int n = 0, expected = 6;                     // MBAP header first, then PDU
  while (millis() - t < 2000) {
    while (client.available() && n < respMax) resp[n++] = client.read();
    if (n >= 6) expected = 6 + ((resp[4] << 8) | resp[5]);  // full frame length
    if (n >= expected) return n;
    delay(1);
  }
  Serial.println("Timeout");
  return 0;
}

// FC03 - Read Holding Registers
bool readHoldingRegs(uint16_t addr, uint16_t qty, uint16_t *out) {
  uint8_t req[12], resp[64];
  transId++;
  req[0] = transId >> 8;  req[1] = transId & 0xFF;   // Transaction ID
  req[2] = 0;             req[3] = 0;                // Protocol ID
  req[4] = 0;             req[5] = 6;                // Length
  req[6] = unitId;                                   // Unit ID
  req[7] = 0x03;                                     // Function code
  req[8] = addr >> 8;     req[9]  = addr & 0xFF;
  req[10] = qty >> 8;     req[11] = qty & 0xFF;

  int n = modbusTransaction(req, 12, resp, sizeof(resp));
  if (n < 9) return false;
  if (resp[7] & 0x80) {
    Serial.print("Modbus exception: "); Serial.println(resp[8]);
    return false;
  }
  for (int i = 0; i < qty; i++)
    out[i] = (resp[9 + i * 2] << 8) | resp[10 + i * 2];
  return true;
}

// FC06 - Write Single Register
bool writeSingleReg(uint16_t addr, uint16_t value) {
  uint8_t req[12], resp[64];
  transId++;
  req[0] = transId >> 8;  req[1] = transId & 0xFF;
  req[2] = 0;             req[3] = 0;
  req[4] = 0;             req[5] = 6;
  req[6] = unitId;
  req[7] = 0x06;
  req[8] = addr >> 8;     req[9]  = addr & 0xFF;
  req[10] = value >> 8;   req[11] = value & 0xFF;

  int n = modbusTransaction(req, 12, resp, sizeof(resp));
  if (n < 9) return false;
  if (resp[7] & 0x80) {
    Serial.print("Modbus exception: "); Serial.println(resp[8]);
    return false;
  }
  return n >= 12;
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X-CPU Modbus TCP Master test");

  pinMode(38, OUTPUT);            // PORT_RST - same as your board sketch
  digitalWrite(38, HIGH);
  delay(100);

  SPI.begin(SCLK, MISO, MOSI);
  Ethernet.init(ETH_CS);

  if (Ethernet.begin(mac) == 0) {              // try DHCP first
    Serial.println("DHCP failed, using static IP");
    Ethernet.begin(mac, localIP);
  }
  delay(1000);

  if (Ethernet.hardwareStatus() == EthernetNoHardware)
    Serial.println("W5500 not found");
  if (Ethernet.linkStatus() == LinkOFF)
    Serial.println("Ethernet cable not connected");

  Serial.print("My IP: ");
  Serial.println(Ethernet.localIP());

  while (!findSlave()) delay(3000);            // keep scanning until found
}

void loop() {
  static uint16_t counter = 0;
  uint16_t regs[4];

  // Read holding registers 0..3
  if (readHoldingRegs(0, 4, regs)) {
    Serial.print("Holding regs 0-3: ");
    for (int i = 0; i < 4; i++) { Serial.print(regs[i]); Serial.print("  "); }
    Serial.println();
  } else {
    Serial.println("Read failed");
  }

  // Write an incrementing value to register 10
  if (writeSingleReg(10, counter++)) {
    Serial.print("Wrote reg 10 = "); Serial.println(counter - 1);
  } else {
    Serial.println("Write failed");
  }

  delay(2000);
}
```

## Modbus TCP Slave Program:
```cpp
// NORVI X-CPU-ESPS3-X1 -V2-N16R2  -  Modbus TCP SLAVE test (W5500 Ethernet)
// Supports: FC03 Read Holding, FC04 Read Input (same data),
//           FC06 Write Single Register, FC16 Write Multiple Registers

#include <SPI.h>
#include <Ethernet.h>

#define ETH_CS 1
#define MISO   13
#define MOSI   11
#define SCLK   12

byte mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED};
IPAddress localIP(192, 168, 1, 50);        // used only if DHCP fails

const uint8_t  unitId  = 1;
const uint16_t NUM_REGS = 100;
uint16_t regs[NUM_REGS];                   // Modbus register table

class ModbusServer : public EthernetServer {
public:
  ModbusServer(uint16_t port) : EthernetServer(port) {}
  void begin(uint16_t port = 0) { EthernetServer::begin(); }
};

ModbusServer server(502);

void sendException(EthernetClient &c, uint8_t *h, uint8_t fc, uint8_t code) {
  uint8_t r[9];
  r[0] = h[0]; r[1] = h[1];                // Transaction ID
  r[2] = 0;    r[3] = 0;                   // Protocol ID
  r[4] = 0;    r[5] = 3;                   // Length
  r[6] = h[6];                             // Unit ID
  r[7] = fc | 0x80;
  r[8] = code;
  c.write(r, 9);
}

void handleRequest(EthernetClient &c) {
  uint8_t h[7], pdu[260], r[260];

  if (c.available() < 7) return;
  for (int i = 0; i < 7; i++) h[i] = c.read();

  uint16_t len = (h[4] << 8) | h[5];       // bytes after this field (unit + PDU)
  int pduLen = len - 1;
  if (pduLen < 1 || pduLen > 253) {        // bad frame: throw data away
    while (c.available()) c.read();
    return;
  }

  unsigned long t = millis();              // wait for the rest of the frame
  while (c.available() < pduLen && millis() - t < 200) delay(1);
  if (c.available() < pduLen) {
    while (c.available()) c.read();
    return;
  }
  for (int i = 0; i < pduLen; i++) pdu[i] = c.read();

  if (h[6] != unitId && h[6] != 0xFF) return;   // not for us

  uint8_t  fc   = pdu[0];
  uint16_t addr = (pdu[1] << 8) | pdu[2];
  uint16_t qty  = (pdu[3] << 8) | pdu[4];

  // Common response header
  r[0] = h[0]; r[1] = h[1]; r[2] = 0; r[3] = 0; r[6] = h[6]; r[7] = fc;

  if (fc == 0x03 || fc == 0x04) {                       // ---- Read registers
    if (qty < 1 || qty > 125 || addr + qty > NUM_REGS) {
      sendException(c, h, fc, 2); return;
    }
    r[8] = qty * 2;
    for (int i = 0; i < qty; i++) {
      r[9 + i * 2]  = regs[addr + i] >> 8;
      r[10 + i * 2] = regs[addr + i] & 0xFF;
    }
    uint16_t l = 3 + qty * 2;
    r[4] = l >> 8; r[5] = l & 0xFF;
    c.write(r, 6 + l);

  } else if (fc == 0x06) {                              // ---- Write single
    if (addr >= NUM_REGS) { sendException(c, h, fc, 2); return; }
    regs[addr] = qty;                                   // 'qty' field holds the value
    r[4] = 0; r[5] = 6;
    memcpy(&r[8], &pdu[1], 4);                          // echo address + value
    c.write(r, 12);

  } else if (fc == 0x10) {                              // ---- Write multiple
    if (qty < 1 || qty > 123 || addr + qty > NUM_REGS) {
      sendException(c, h, fc, 2); return;
    }
    for (int i = 0; i < qty; i++)
      regs[addr + i] = (pdu[6 + i * 2] << 8) | pdu[7 + i * 2];
    r[4] = 0; r[5] = 6;
    memcpy(&r[8], &pdu[1], 4);                          // echo address + quantity
    c.write(r, 12);

  } else {
    sendException(c, h, fc, 1);                         // illegal function
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X-CPU Modbus TCP Slave test");

  pinMode(38, OUTPUT);                     // PORT_RST - same as your board sketch
  digitalWrite(38, HIGH);
  delay(100);

  SPI.begin(SCLK, MISO, MOSI);
  Ethernet.init(ETH_CS);

  if (Ethernet.begin(mac) == 0) {          // DHCP first
    Serial.println("DHCP failed, using static IP");
    Ethernet.begin(mac, localIP);
  }
  delay(1000);

  if (Ethernet.hardwareStatus() == EthernetNoHardware)
    Serial.println("W5500 not found");
  if (Ethernet.linkStatus() == LinkOFF)
    Serial.println("Ethernet cable not connected");

  server.begin();
  Serial.print("Modbus TCP slave listening at ");
  Serial.print(Ethernet.localIP());
  Serial.println(":502  (Unit ID 1)");

  regs[1] = 1000;                          // some starting values
  regs[2] = 2000;
}

void loop() {
  Ethernet.maintain();                     // keep DHCP lease alive

  // Update some registers so a master can see live data
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate >= 1000) {
    lastUpdate = millis();
    regs[0] = millis() / 1000;             // reg 0 = uptime in seconds
  }

  // Serve Modbus requests
  EthernetClient c = server.available();
  if (c) handleRequest(c);

  // Report writes from the master (register 10)
  static uint16_t lastReg10 = 0;
  if (regs[10] != lastReg10) {
    lastReg10 = regs[10];
    Serial.print("Master wrote reg 10 = ");
    Serial.println(lastReg10);
  }
}
```
