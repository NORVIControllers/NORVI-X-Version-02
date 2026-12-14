/*
  NORVI X1 (CPU-ESPS3-X1) + X-DI16 -> Modbus TCP server
  Port 502, unit ID 1, function codes 03 and 04 (read only), addresses are 0-based.

  Addr   Content                 Notes
  0-15   IN1..IN16 state         1 = ON (above 15 V), 0 = OFF (below 5 V)
  16     Input bitmask           bit0 = IN1 ... bit15 = IN16 (value 0-65535)
  17     Heartbeat               +1 every poll cycle
  18     X-DI16 module status    1 = PCA9555 answers on I2C and holds the expected setup, 0 = not answering
                                 (while 0, registers 0-16 are 0)

  The X-DI16 is read through a PCA9555 16-bit I2C expander (SDA = IO8, SCL = IO9). No other GPIO of the X1 is used.
  I2C address: DIP 1-3 select 0x27 (all OFF, default), 0x26, 0x25, 0x24, 0x23, 0x22, 0x21, 0x20 (user guide and
  datasheet agree). DIP 4 is not used. The sketch only talks to DI16_ADDR. It does NOT scan 0x20-0x27: other expander
  families use that range, and writing to the wrong module could switch its outputs. It also never writes to 0x75
  (the PCA9539 on the CPU side of the expansion port). If you change the DIP switches, change DI16_ADDR.

  Input order (IN_BIT below): IN1-IN8 = port 0 bits 0-7, IN9-IN16 = port 1 bits 8-15, in order. This follows the user
  guide's test sketch (it reads channels 0..15 in sequence through a library). NOT yet checked on hardware. The X-Q16
  numbers port 1 in reverse for its outputs, so if IN9-IN16 come out mirrored, change IN_BIT.
  NOT yet checked on hardware either: the level that means "input ON" (INPUT_ACTIVE_LEVEL). The user guide does not say.
  The Serial Monitor prints the raw 16-bit expander word as RAW 0xNNNN to help check both.

  The inputs are opto-isolated 24 V DC (0-30 V, ON above 15 V, OFF below 5 V, sinking or sourcing, one shared DCOM).
  The module reports ON or OFF only. It cannot measure the voltage. There is no debounce: the state registers
  follow the inputs (read every READ_MS).
  Arduino IDE: USB CDC On Boot "Enabled", Flash Size 16MB, PSRAM "QSPI PSRAM" (as in the X-DI16 user guide).
  Build note: Ethernet library 2.0.2 does not implement Server::begin(uint16_t), which the ESP32 core (2.0.x)
  declares as pure virtual. ModbusServer below adds it, so no library patch is needed.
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

#define DI16_ADDR           0x27    // X-DI16 I2C address (DIP 1-3 OFF = 0x27; 0x20-0x27 possible)
#define INPUT_ACTIVE_LEVEL  0       // expander bit value when the input is ON (0 = LOW, 1 = HIGH). Not yet checked on hardware
#define READ_MS             5       // how often the inputs are read
#define POLL_MS             1000    // heartbeat, I2C check and Serial print period
// -----------------------

// X1 pins
#define SDA_PIN  8
#define SCL_PIN  9
// Expander bit of IN1..IN16: IN1-IN8 = port 0 bits 0-7, IN9-IN16 = port 1 bits 8-15 (assumed, not yet checked on hardware)
const uint8_t IN_BIT[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };

// PCA9555 command bytes (the first register of each pair: port 0, then port 1)
#define PCA_REG_INPUT    0x00
#define PCA_REG_OUTPUT   0x02
#define PCA_REG_POLARITY 0x04
#define PCA_REG_CONFIG   0x06       // 0 = output, 1 = input
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

#define NUM_IN         16
#define REG_STATE      0
#define REG_MASK       16
#define REG_HEARTBEAT  17
#define REG_MODULE     18
#define REG_COUNT      19

// Wrapper so the sketch compiles with Ethernet 2.0.2 + ESP32 core 2.0.x
class ModbusServer : public EthernetServer {
public:
  ModbusServer(uint16_t port) : EthernetServer(port) {}
  void begin(uint16_t port = 0) { (void)port; EthernetServer::begin(); }
};

uint16_t regs[REG_COUNT];
ModbusServer server(MODBUS_PORT);
uint32_t lastPoll = 0;
uint32_t lastRead = 0;
uint16_t lastRaw = 0xFFFF;          // last raw expander word, for the Serial Monitor
bool     moduleOk = false;
const uint8_t di16Addr = DI16_ADDR;

// ---- X-DI16 over I2C (PCA9555) ----
// Writes a register pair in one transmission: low byte to port 0, high byte to port 1.
bool pcaWrite16(uint8_t reg, uint16_t val) {
  Wire.beginTransmission(di16Addr);
  Wire.write(reg);
  Wire.write((uint8_t)(val & 0xFF));
  Wire.write((uint8_t)(val >> 8));
  return Wire.endTransmission() == 0;
}

bool pcaRead16(uint8_t reg, uint16_t &val) {
  Wire.beginTransmission(di16Addr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint8_t)di16Addr, (uint8_t)2) != 2) {
    while (Wire.available()) Wire.read();
    return false;
  }
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  val = (uint16_t)lo | ((uint16_t)hi << 8);
  return true;
}

// All sixteen pins are inputs, no polarity inversion
bool pcaSetup() {
  return pcaWrite16(PCA_REG_POLARITY, 0x0000) && pcaWrite16(PCA_REG_CONFIG, 0xFFFF);
}

bool moduleAnswers() {
  Wire.beginTransmission(di16Addr);
  return Wire.endTransmission() == 0;
}

void clearInputs() {
  for (int i = 0; i < NUM_IN; i++) regs[REG_STATE + i] = 0;
  regs[REG_MASK] = 0;
}

// Read the expander and publish the states. Returns false if the module did not answer.
bool readInputs() {
  uint16_t w;
  if (!pcaRead16(PCA_REG_INPUT, w)) return false;
  lastRaw = w;
  uint16_t mask = 0;
  for (int i = 0; i < NUM_IN; i++) {
    bool high = (w >> IN_BIT[i]) & 1;
    uint16_t on = (high == (INPUT_ACTIVE_LEVEL != 0)) ? 1 : 0;
    regs[REG_STATE + i] = on;
    mask |= (uint16_t)(on << i);
  }
  regs[REG_MASK] = mask;
  return true;
}

// Once per poll cycle: is the module there and still configured as inputs?
// If it was reset (for example a power dip) or is not found, set it up again.
void checkModule() {
  uint16_t cfg = 0;
  bool ok = pcaRead16(PCA_REG_CONFIG, cfg);
  if (!ok && moduleAnswers()) {
    Serial.print("X-DI16 found at 0x");
    Serial.println(di16Addr, HEX);
    ok = pcaSetup();
  } else if (ok && cfg != 0xFFFF) {
    Serial.println("X-DI16 setup lost, setting it up again");
    ok = pcaSetup();
  }
  moduleOk = ok;
  regs[REG_MODULE] = ok ? 1 : 0;
  if (!ok) clearInputs();
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  Serial.print(" | IN1-16 ");
  for (int i = 0; i < NUM_IN; i++) Serial.print(regs[REG_STATE + i] ? "1" : "0");
  Serial.print(" | RAW 0x");
  if (lastRaw < 0x1000) Serial.print("0");
  if (lastRaw < 0x100)  Serial.print("0");
  if (lastRaw < 0x10)   Serial.print("0");
  Serial.print(lastRaw, HEX);
  Serial.print(" | X-DI16 ");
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

  if (fc != 0x03 && fc != 0x04) { sendException(c, req, 0x01); return; }
  if (len != 6)                 { sendException(c, req, 0x03); return; }

  uint16_t addr = (req[8] << 8) | req[9];
  uint16_t qty  = (req[10] << 8) | req[11];
  if (qty < 1 || qty > 125)      { sendException(c, req, 0x03); return; }
  if (addr + qty > REG_COUNT)    { sendException(c, req, 0x02); return; }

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
  for (int i = 0; i < REG_COUNT; i++) regs[i] = 0;
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(50);               // a missing module must not block the loop

  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X1 + X-DI16 Modbus TCP server");

  moduleOk = moduleAnswers() && pcaSetup();
  regs[REG_MODULE] = moduleOk ? 1 : 0;
  if (moduleOk) {
    Serial.print("X-DI16 at I2C 0x");
    Serial.print(di16Addr, HEX);
    Serial.println(": found");
    readInputs();
  } else {
    Serial.print("X-DI16: NOT FOUND at 0x");
    Serial.print(di16Addr, HEX);
    Serial.println(" (check the module, the DIP switches and DI16_ADDR)");
  }

  startEthernet();
  server.begin();

  Serial.print("Modbus TCP server at ");
  Serial.print(Ethernet.localIP());
  Serial.print(":");
  Serial.print(MODBUS_PORT);
  Serial.print("  unit ID ");
  Serial.println(UNIT_ID);
}

void loop() {
  Ethernet.maintain();

  EthernetClient client = server.available();
  if (client) handleRequest(client);

  if (millis() - lastRead >= READ_MS) {
    lastRead = millis();
    if (moduleOk && !readInputs()) {   // module stopped answering
      moduleOk = false;
      regs[REG_MODULE] = 0;
      clearInputs();
    }
  }

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    regs[REG_HEARTBEAT]++;
    checkModule();
    if (moduleOk) readInputs();
    printStatus();
  }
}
