/*
  NORVI X1 (CPU-ESPS3-X1) + X-Q8 -> Modbus TCP server
  Port 502, unit ID 1, addresses are 0-based.
  Read:  function codes 03 and 04 (same block)
  Write: function code 06 (single register) and 16 (multiple registers)

  Addr   Content                 Access      Notes
  0-7    TR1..TR8 output state   read/write  1 = ON (terminal sources 24 V), 0 = OFF (terminal floating)
  8      Output bitmask          read/write  bit0 = TR1 ... bit7 = TR8 (value 0-255)
  9      Heartbeat               read only   +1 every poll cycle
  10     X-Q8 module status      read only   1 = PCA9538 answers on I2C and holds the expected setup, 0 = not answering

  The X-Q8 is switched through a PCA9538 I2C expander (SDA = IO8, SCL = IO9, reset = IO21).
  I2C address: the datasheet block diagram and the user guide's example sketch use a PCA9538 at 0x73 (DIP 1 and 2 OFF);
  0x72, 0x71 and 0x70 are the other DIP settings. The user guide text also mentions 0x75: that is the PCA9539 on the
  CPU side of the expansion port (CS1.. pins), NOT the X-Q8, so this sketch never writes to 0x75.
  The sketch tries Q8_ADDR first and then scans 0x70-0x73. The Serial Monitor prints the address it found.
  Output n is PCA9538 bit n-1 (IO0..IO7), same as the X-R4. NOT yet checked on hardware: the user guide's example
  sketch numbers the channels TR1 = 1 ... TR8 = 8 through a library whose bit numbering is not documented.
  If the wrong terminal switches, change OUT_BIT below. Output ON = bit HIGH (user guide example: digitalWrite HIGH).
  The module has no load feedback. The state registers show what the X1 has commanded and read back from the
  PCA9538, not whether 24 V reaches the load or whether a PTC fuse has tripped. Use the module LEDs for that.
  A failed I2C write is answered with Modbus exception 4 and the registers are not changed.
  Arduino IDE: USB CDC On Boot "Enabled", Flash Size 16MB, PSRAM "QSPI PSRAM" (as in the X-Q8 user guide).
*/
#include <SPI.h>
#include <Ethernet.h>
#include <Wire.h>

// ---- User settings ----
#define MODBUS_PORT  502
#define UNIT_ID      1
#define USE_DHCP     true           // false = use the static IP below
IPAddress staticIp(192, 168, 1, 100);
IPAddress gatewayIp(192, 168, 1, 1);
IPAddress subnetMask(255, 255, 255, 0);
IPAddress dnsIp(192, 168, 1, 1);

#define Q8_ADDR         0x73        // X-Q8 I2C address tried first: 0x73 (DIP 1,2 OFF), 0x72, 0x71, 0x70 (0x70-0x73 are scanned)
#define OUTPUT_ON_LEVEL 1           // PCA9538 bit value that switches an output ON (1 = HIGH per the user guide example)
#define COMM_TIMEOUT_MS 0           // 0 = off. Otherwise all outputs switch OFF if no Modbus request arrives for this long
#define POLL_MS         1000        // heartbeat, I2C check and Serial print period
// -----------------------

// X1 pins
#define SDA_PIN  8
#define SCL_PIN  9
#define PCA_RST  21                 // PCA9538 reset, active low
const uint8_t OUT_BIT[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };   // PCA9538 bit of TR1..TR8 (assumed, not yet checked on hardware)

// PCA9538 registers
#define PCA_REG_INPUT   0x00
#define PCA_REG_OUTPUT  0x01
#define PCA_REG_POLARITY 0x02
#define PCA_REG_CONFIG  0x03        // 0 = output, 1 = input
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

#define NUM_OUT        8
#define REG_STATE      0
#define REG_MASK       8
#define REG_HEARTBEAT  9
#define REG_MODULE     10
#define REG_COUNT      11
#define REG_WRITABLE   9            // registers 0-8 can be written

uint16_t regs[REG_COUNT];
EthernetServer server(MODBUS_PORT);
uint32_t lastPoll = 0;
uint32_t lastRequest = 0;
uint8_t q8Addr = Q8_ADDR;           // address actually in use (set by findModule)

// ---- X-Q8 over I2C (PCA9538) ----
bool pcaWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(q8Addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool pcaRead(uint8_t reg, uint8_t &val) {
  Wire.beginTransmission(q8Addr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint8_t)q8Addr, (uint8_t)1) != 1) {
    while (Wire.available()) Wire.read();
    return false;
  }
  val = Wire.read();
  return true;
}

// PCA9538 output byte for a set of output states (state registers 0-7)
uint8_t outputByte(const uint16_t *st) {
  uint8_t b = 0;
  for (int i = 0; i < NUM_OUT; i++) {
    bool on = st[i] != 0;
    if (on == (OUTPUT_ON_LEVEL != 0)) b |= (1 << OUT_BIT[i]);
  }
  return b;
}

// Make the module match the given states. Output register first, then direction,
// so no output switches while the pins are still inputs.
bool pcaSetup(const uint16_t *st) {
  return pcaWrite(PCA_REG_OUTPUT, outputByte(st)) &&
         pcaWrite(PCA_REG_POLARITY, 0x00) &&
         pcaWrite(PCA_REG_CONFIG, 0x00);
}

// Look for the X-Q8: Q8_ADDR first, then 0x70-0x73 (never 0x75, that is the CPU's PCA9539)
bool findModule() {
  uint8_t list[5] = { Q8_ADDR, 0x73, 0x72, 0x71, 0x70 };
  for (int i = 0; i < 5; i++) {
    Wire.beginTransmission(list[i]);
    if (Wire.endTransmission() == 0) { q8Addr = list[i]; return true; }
  }
  return false;
}

// Drive the outputs from the state registers. Returns false if the module did not accept it.
bool applyOutputs() {
  bool ok = pcaWrite(PCA_REG_OUTPUT, outputByte(&regs[REG_STATE]));
  if (!ok) regs[REG_MODULE] = 0;
  return ok;
}

void allOff() {
  for (int i = 0; i < REG_WRITABLE; i++) regs[i] = 0;
  applyOutputs();
}

// Once per poll cycle: is the module there and still set up as outputs with the expected pattern?
// If it was reset (for example a power dip) or is not found, find it and set it up again.
void checkModule() {
  uint8_t cfg = 0xFF, out = 0xFF;
  bool ok = pcaRead(PCA_REG_CONFIG, cfg) && pcaRead(PCA_REG_OUTPUT, out);
  if (!ok && findModule()) {
    Serial.print("X-Q8 found at 0x");
    Serial.println(q8Addr, HEX);
    ok = pcaSetup(&regs[REG_STATE]);
  } else if (ok && (cfg != 0x00 || out != outputByte(&regs[REG_STATE]))) {
    Serial.println("X-Q8 setup lost, setting it up again");
    ok = pcaSetup(&regs[REG_STATE]);
  }
  regs[REG_MODULE] = ok ? 1 : 0;
}

void rebuildMask() {
  uint16_t mask = 0;
  for (int i = 0; i < NUM_OUT; i++) if (regs[REG_STATE + i]) mask |= 1 << i;
  regs[REG_MASK] = mask;
}

// Check a value for a register. Returns false if it is not allowed.
bool valueOk(uint16_t addr, uint16_t value) {
  if (addr < REG_MASK)  return value <= 1;
  if (addr == REG_MASK) return value <= 255;
  return false;
}

// Store a value (already checked) in a register
void storeValue(uint16_t addr, uint16_t value) {
  if (addr == REG_MASK) {
    for (int i = 0; i < NUM_OUT; i++) regs[REG_STATE + i] = (value >> i) & 1;
  } else {
    regs[addr] = value;
  }
  rebuildMask();
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  for (int i = 0; i < NUM_OUT; i++) {
    Serial.print(" | TR");
    Serial.print(i + 1);
    Serial.print(" ");
    Serial.print(regs[REG_STATE + i] ? "ON " : "OFF");
  }
  Serial.print(" | X-Q8 ");
  Serial.println(regs[REG_MODULE] ? "OK" : "NOT RESPONDING");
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
    uint16_t saved[REG_WRITABLE];
    memcpy(saved, regs, sizeof(saved));
    storeValue(addr, value);
    if (!applyOutputs()) {           // the module did not accept it: undo and report
      memcpy(regs, saved, sizeof(saved));
      sendException(c, req, 0x04);
      return;
    }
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
    uint16_t saved[REG_WRITABLE];
    memcpy(saved, regs, sizeof(saved));
    for (uint16_t i = 0; i < qty; i++) {
      uint16_t v = (req[13 + 2 * i] << 8) | req[14 + 2 * i];
      storeValue(addr + i, v);
    }
    if (!applyOutputs()) {           // the module did not accept it: undo and report
      memcpy(regs, saved, sizeof(saved));
      sendException(c, req, 0x04);
      return;
    }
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
  pinMode(PCA_RST, OUTPUT);
  digitalWrite(PCA_RST, LOW);        // reset the PCA9538, then release it
  delay(10);
  digitalWrite(PCA_RST, HIGH);
  delay(10);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(50);               // a missing module must not block the loop
  bool found = findModule();
  regs[REG_MODULE] = (found && pcaSetup(&regs[REG_STATE])) ? 1 : 0;

  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X1 + X-Q8 Modbus TCP server");
  if (regs[REG_MODULE]) {
    Serial.print("X-Q8 at I2C 0x");
    Serial.print(q8Addr, HEX);
    Serial.println(": found");
  } else {
    Serial.println("X-Q8: NOT FOUND on 0x70-0x73 (check the module, the DIP switches and Q8_ADDR)");
  }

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
    checkModule();
    printStatus();
  }
}
