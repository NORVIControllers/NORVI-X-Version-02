/*
  NORVI X1 (CPU-ESPS3-X1) + X-Q4 -> Modbus TCP server
  Port 502, unit ID 1, addresses are 0-based.
  Read:  function codes 03 and 04 (same block)
  Write: function code 06 (single register) and 16 (multiple registers)

  Addr   Content                Access      Notes
  0-3    TR1..TR4 output state  read/write  1 = ON (terminal sources 24 V), 0 = OFF (terminal floating)
  4      Output bitmask         read/write  bit0 = TR1 ... bit3 = TR4 (value 0-15)
  5      Heartbeat              read only   +1 every poll cycle

  Outputs: TR1 = IO14, TR2 = IO37, TR3 = IO41, TR4 = IO35
  (Tested on hardware. The X-Q4 user guide lists TR2 = IO35 and TR4 = IO37, which are swapped on the unit tested.)
  The X-Q4 has no load feedback. The state registers show what the X1 is driving,
  not the current in the load. Use the module LEDs to confirm.
  Arduino IDE: PSRAM must be "QSPI PSRAM" (IO35 and IO37 are not usable with OPI PSRAM).
*/
#include <SPI.h>
#include <Ethernet.h>

// ---- User settings ----
#define MODBUS_PORT  502
#define UNIT_ID      1
#define USE_DHCP     true           // false = use the static IP below
IPAddress staticIp(192, 168, 1, 100);
IPAddress gatewayIp(192, 168, 1, 1);
IPAddress subnetMask(255, 255, 255, 0);
IPAddress dnsIp(192, 168, 1, 1);

#define OUTPUT_ON_LEVEL HIGH        // GPIO level that switches the output ON (HIGH per the user guide)
#define COMM_TIMEOUT_MS 0           // 0 = off. Otherwise all outputs switch OFF if no Modbus request arrives for this long
#define POLL_MS      1000           // heartbeat and Serial print period
// -----------------------

// X1 pins
const uint8_t OUT_PIN[4] = { 14, 37, 41, 35 };   // TR1, TR2, TR3, TR4
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

#define REG_STATE      0
#define REG_MASK       4
#define REG_HEARTBEAT  5
#define REG_COUNT      6
#define REG_WRITABLE   5            // registers 0-4 can be written

uint16_t regs[REG_COUNT];
EthernetServer server(MODBUS_PORT);
uint32_t lastPoll = 0;
uint32_t lastRequest = 0;

// Drive the pins from the state registers
void applyOutputs() {
  for (int i = 0; i < 4; i++) {
    digitalWrite(OUT_PIN[i], regs[REG_STATE + i] ? OUTPUT_ON_LEVEL : !OUTPUT_ON_LEVEL);
  }
}

void allOff() {
  for (int i = 0; i < 5; i++) regs[i] = 0;
  applyOutputs();
}

void rebuildMask() {
  uint16_t mask = 0;
  for (int i = 0; i < 4; i++) if (regs[REG_STATE + i]) mask |= 1 << i;
  regs[REG_MASK] = mask;
}

// Check a value for a register. Returns false if it is not allowed.
bool valueOk(uint16_t addr, uint16_t value) {
  if (addr < REG_MASK)  return value <= 1;
  if (addr == REG_MASK) return value <= 15;
  return false;
}

// Store a value (already checked) in a register
void storeValue(uint16_t addr, uint16_t value) {
  if (addr == REG_MASK) {
    for (int i = 0; i < 4; i++) regs[REG_STATE + i] = (value >> i) & 1;
  } else {
    regs[addr] = value;
  }
  rebuildMask();
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  for (int i = 0; i < 4; i++) {
    Serial.print(" | TR");
    Serial.print(i + 1);
    Serial.print(" ");
    Serial.print(regs[REG_STATE + i] ? "ON " : "OFF");
  }
  Serial.println();
}

// ---- Modbus TCP ----
bool readExact(EthernetClient &c, uint8_t *buf, size_t n, uint32_t timeoutMs) {
  uint32_t start = millis();
  size_t got = 0;
  while (got < n) {
    if (c.available()) {
      buf[got++] = (uint8_t)c.read();
    } else if (!c.connected() || millis() - start > timeoutMs) {
      return false;
    }
  }
  return true;
}

void sendException(EthernetClient &c, const uint8_t *req, uint8_t code) {
  uint8_t r[9] = { req[0], req[1], 0, 0, 0, 3, req[6], (uint8_t)(req[7] | 0x80), code };
  c.write(r, 9);
}

void handleRequest(EthernetClient &c) {
  uint8_t req[262];
  if (!readExact(c, req, 7, 100)) { c.stop(); return; }

  uint16_t protoId = (req[2] << 8) | req[3];
  uint16_t len     = (req[4] << 8) | req[5];
  if (protoId != 0 || len < 2 || len > 255) { c.stop(); return; }
  if (!readExact(c, req + 7, len - 1, 100)) { c.stop(); return; }

  uint8_t unit = req[6];
  uint8_t fc   = req[7];
  if (unit != UNIT_ID && unit != 0xFF) return;

  lastRequest = millis();

  // ---- Read holding / input registers ----
  if (fc == 0x03 || fc == 0x04) {
    if (len != 6)                 { sendException(c, req, 0x03); return; }
    uint16_t addr = (req[8] << 8) | req[9];
    uint16_t qty  = (req[10] << 8) | req[11];
    if (qty < 1 || qty > 125)     { sendException(c, req, 0x03); return; }
    if (addr + qty > REG_COUNT)   { sendException(c, req, 0x02); return; }

    uint8_t resp[9 + 2 * 125];
    uint16_t rlen = 3 + 2 * qty;
    resp[0] = req[0]; resp[1] = req[1];
    resp[2] = 0;      resp[3] = 0;
    resp[4] = rlen >> 8; resp[5] = rlen & 0xFF;
    resp[6] = req[6]; resp[7] = fc; resp[8] = 2 * qty;
    for (uint16_t i = 0; i < qty; i++) {
      resp[9 + 2 * i]  = regs[addr + i] >> 8;
      resp[10 + 2 * i] = regs[addr + i] & 0xFF;
    }
    c.write(resp, 9 + 2 * qty);
    return;
  }

  // ---- Write single register (06) ----
  if (fc == 0x06) {
    if (len != 6)                    { sendException(c, req, 0x03); return; }
    uint16_t addr  = (req[8] << 8) | req[9];
    uint16_t value = (req[10] << 8) | req[11];
    if (addr >= REG_WRITABLE)        { sendException(c, req, 0x02); return; }
    if (!valueOk(addr, value))       { sendException(c, req, 0x03); return; }
    storeValue(addr, value);
    applyOutputs();
    c.write(req, 12);                // the response echoes the request
    return;
  }

  // ---- Write multiple registers (16) ----
  if (fc == 0x10) {
    if (len < 8)                     { sendException(c, req, 0x03); return; }
    uint16_t addr = (req[8] << 8) | req[9];
    uint16_t qty  = (req[10] << 8) | req[11];
    uint8_t  bc   = req[12];
    if (qty < 1 || qty > 123 || bc != 2 * qty || len != 7 + bc) { sendException(c, req, 0x03); return; }
    if (addr + qty > REG_WRITABLE)   { sendException(c, req, 0x02); return; }
    for (uint16_t i = 0; i < qty; i++) {                 // check everything first, then write
      uint16_t v = (req[13 + 2 * i] << 8) | req[14 + 2 * i];
      if (!valueOk(addr + i, v))     { sendException(c, req, 0x03); return; }
    }
    for (uint16_t i = 0; i < qty; i++) {
      uint16_t v = (req[13 + 2 * i] << 8) | req[14 + 2 * i];
      storeValue(addr + i, v);
    }
    applyOutputs();
    uint8_t r[12] = { req[0], req[1], 0, 0, 0, 6, req[6], 0x10, req[8], req[9], req[10], req[11] };
    c.write(r, 12);
    return;
  }

  sendException(c, req, 0x01);       // function code not supported
}

// ---- Ethernet ----
void startEthernet() {
  SPI.begin(ETH_SCK, ETH_MISO, ETH_MOSI, ETH_CS);
  pinMode(ETH_RST, OUTPUT);
  digitalWrite(ETH_RST, LOW);
  delay(50);
  digitalWrite(ETH_RST, HIGH);
  delay(300);
  Ethernet.init(ETH_CS);

  uint8_t mac[6];
  uint64_t id = ESP.getEfuseMac();
  mac[0] = 0x02;
  for (int i = 1; i < 6; i++) mac[i] = (id >> (8 * (i - 1))) & 0xFF;

  bool ok = false;
  if (USE_DHCP) {
    Serial.println("Starting Ethernet with DHCP...");
    ok = (Ethernet.begin(mac, 10000) != 0);
    if (!ok) Serial.println("DHCP failed, falling back to static IP");
  }
  if (!ok) Ethernet.begin(mac, staticIp, dnsIp, gatewayIp, subnetMask);

  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    Serial.println("ERROR: Ethernet chip not found");
  }
  if (Ethernet.linkStatus() == LinkOFF) {
    Serial.println("WARNING: Ethernet cable not connected");
  }
}

void setup() {
  // Outputs first, and OFF, so nothing switches on while the X1 boots
  for (int i = 0; i < REG_COUNT; i++) regs[i] = 0;
  for (int i = 0; i < 4; i++) {
    pinMode(OUT_PIN[i], OUTPUT);
  }
  applyOutputs();

  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X1 + X-Q4 Modbus TCP server");

  startEthernet();
  server.begin();

  Serial.print("Modbus TCP server at ");
  Serial.print(Ethernet.localIP());
  Serial.print(":");
  Serial.print(MODBUS_PORT);
  Serial.print("  unit ID ");
  Serial.println(UNIT_ID);

  lastRequest = millis();
}

void loop() {
  Ethernet.maintain();

  EthernetClient client = server.available();
  if (client) handleRequest(client);

  if (COMM_TIMEOUT_MS > 0 && regs[REG_MASK] != 0 && millis() - lastRequest > COMM_TIMEOUT_MS) {
    allOff();                        // no Modbus traffic: fail safe
    Serial.println("Modbus timeout: all outputs OFF");
  }

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    regs[REG_HEARTBEAT]++;
    printStatus();
  }
}
