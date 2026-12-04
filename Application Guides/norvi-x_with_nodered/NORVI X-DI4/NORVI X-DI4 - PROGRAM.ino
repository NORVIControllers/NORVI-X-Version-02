/*
  NORVI X1 (CPU-ESPS3-X1) + X-DI4 -> Modbus TCP server
  Port 502, unit ID 1, function codes 03 and 04, addresses are 0-based.

  Addr   Content                Notes
  0-3    IN1..IN4 state         1 = ON (above 15 V), 0 = OFF (below 5 V)
  4      Input bitmask          bit0 = IN1 ... bit3 = IN4
  5      Heartbeat              +1 every poll cycle

  Inputs: IN1 = IO5, IN2 = IO6, IN3 = IO7, IN4 = IO10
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

#define ACTIVE_LEVEL LOW            // GPIO level when the input is ON (LOW or HIGH)
#define POLL_MS      1000           // heartbeat and Serial print period
// -----------------------

// X1 pins
const uint8_t IN_PIN[4] = { 5, 6, 7, 10 };
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

#define REG_STATE      0
#define REG_MASK       4
#define REG_HEARTBEAT  5
#define REG_COUNT      6

uint16_t regs[REG_COUNT];
EthernetServer server(MODBUS_PORT);
uint32_t lastPoll = 0;

void readInputs() {
  uint16_t mask = 0;
  for (int i = 0; i < 4; i++) {
    uint16_t on = (digitalRead(IN_PIN[i]) == ACTIVE_LEVEL) ? 1 : 0;
    regs[REG_STATE + i] = on;
    mask |= on << i;
  }
  regs[REG_MASK] = mask;
}

void pollModule() {
  readInputs();
  regs[REG_HEARTBEAT]++;
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  for (int i = 0; i < 4; i++) {
    Serial.print(" | IN");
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
  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X1 + X-DI4 Modbus TCP server");

  for (int i = 0; i < REG_COUNT; i++) regs[i] = 0;
  for (int i = 0; i < 4; i++) pinMode(IN_PIN[i], INPUT);

  startEthernet();
  server.begin();

  Serial.print("Modbus TCP server at ");
  Serial.print(Ethernet.localIP());
  Serial.print(":");
  Serial.print(MODBUS_PORT);
  Serial.print("  unit ID ");
  Serial.println(UNIT_ID);

  pollModule();
}

void loop() {
  Ethernet.maintain();

  EthernetClient client = server.available();
  if (client) handleRequest(client);

  readInputs();                       // keep state registers fresh between polls

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    pollModule();
    printStatus();
  }
}
