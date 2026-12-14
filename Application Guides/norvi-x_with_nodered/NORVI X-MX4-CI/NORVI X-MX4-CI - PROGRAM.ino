/*
  NORVI X1 (CPU-ESPS3-X1) + X-MX4-CI -> Modbus TCP server
  Port 502, unit ID 1, addresses are 0-based.
  Read:  function codes 03 and 04 (same block)
  Write: function code 06 (single register) and 16 (multiple registers), registers 5-9 only

  Addr   Content                    Access      Notes
  0-3    Digital input 1..4         read only   1 = input ON (energised, more than 15 V), 0 = OFF
  4      Digital input bitmask      read only   bit0 = input 1 ... bit3 = input 4
  5-8    Transistor output 1..4     read/write  1 = ON (TRx switched to the 24 V supply), 0 = OFF
  9      Output bitmask             read/write  bit0 = output 1 ... bit3 = output 4 (value 0-15)
  10-13  Current CH1..CH4           read only   mA x 100 (unsigned, 2000 = 20.00 mA), 65535 = channel not readable
  14-17  Raw ADC count CH1..CH4     read only   signed 16-bit (value above 32767 is negative: value - 65536)
  18-21  Analog status CH1..CH4     read only   0 = OK, 65535 = ADS1115 not answering over I2C
  22     Heartbeat                  read only   +1 every poll cycle
  23     Digital section status     read only   1 = PCA9538 answers on I2C and holds the expected setup, 0 = not answering

  The X-MX4-CI has two I2C devices (SDA = IO8, SCL = IO9):
    - PCA9538 expander for the 4 digital inputs and the 4 transistor outputs, reset pin IO21.
      The DIP switches give 0x73 / 0x72 / 0x71 / 0x70; the sketch tries PCA_ADDR first, then scans 0x73-0x70.
    - ADS1115 16-bit ADC for the 4 current inputs. DIP switches give 0x48-0x4B; the sketch tries ADS_ADDR
      first, then scans 0x48-0x4B.
  Each current input has a 5 ohm shunt and an x20 amplifier (datasheet block diagram), so 20 mA = 2 V at the
  ADC. The ADC runs at +/-4.096 V (125 uV per count). The scaling factor mA per count is the one from the
  user guide's analog test code (4.096 / 3269.826).
  The module's outputs are high-side switches (P-channel MOSFET, 0.5 A per channel, resettable fuse in each
  channel). There is no feedback from the output stage: the output registers show what the X1 has commanded
  and read back from the PCA9538, not that the load is really switched. Test with NO load connected first.

  NOT yet checked on hardware: the PCA9538 bit of each input and output. The user guide's test code gives
  the pins as "DO1..DO4 = 1..4" and "DI1..DI4 = 5..8"; as on the X-R4 (where pin n = bit n-1 was confirmed)
  they are taken as bits 0-3 for the outputs and bits 4-7 for the inputs (DO_BIT / DI_BIT below). An output
  is ON when its bit is 1 and an input is ON when its bit reads 0 (the test code inverts the reading).
  The analog inputs are AIN1..AIN4 = ADS1115 AIN0..AIN3 (datasheet block diagram).
  A failed I2C write is answered with Modbus exception 4 and the registers are not changed.
  The sketch reads ONE ADS1115 and ONE PCA9538: with another module of the same kind on the bus (for
  example an X-R4 at 0x73) give each a different address.
  Arduino IDE: USB CDC On Boot "Enabled", Flash Size 16MB, PSRAM "QSPI PSRAM" (as in the X-MX4-CI user guide).
*/
#include <SPI.h>
#include <Ethernet.h>
#include <Wire.h>
#include <math.h>

// ---- User settings ----
#define MODBUS_PORT  502
#define UNIT_ID      1
#define USE_DHCP     true           // false = use the static IP below
IPAddress staticIp(192, 168, 1, 100);
IPAddress gatewayIp(192, 168, 1, 1);
IPAddress subnetMask(255, 255, 255, 0);
IPAddress dnsIp(192, 168, 1, 1);

#define PCA_ADDR        0x73        // PCA9538 address tried first (DIP 1,2 OFF = 0x73; 0x73-0x70 are scanned)
#define ADS_ADDR        0x4A        // ADS1115 address tried first (0x48-0x4B are scanned if it does not answer)
#define COMM_TIMEOUT_MS 0           // 0 = off. Otherwise all outputs switch OFF if no Modbus request arrives for this long
#define AVG_SAMPLES     8           // ADC conversions averaged per channel before the registers update
#define DI_MS           20          // digital inputs are read every 20 ms
#define POLL_MS         1000        // heartbeat, module checks and Serial print period

#define MA_PER_COUNT    (4.096f / 3269.826f)   // mA per ADC count, from the user guide's analog test code
const float MA_GAIN[4]   = { 1.0f, 1.0f, 1.0f, 1.0f };   // per-channel calibration: mA = raw_mA * gain + offset
const float MA_OFFSET[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
// -----------------------

// X1 pins
#define SDA_PIN  8
#define SCL_PIN  9
#define PCA_RST  21                 // PCA9538 reset, active low
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

// PCA9538 bit of each output and input (not yet checked on hardware, see the note above)
const uint8_t DO_BIT[4] = { 0, 1, 2, 3 };
const uint8_t DI_BIT[4] = { 4, 5, 6, 7 };

// PCA9538 registers
#define PCA_REG_INPUT    0x00
#define PCA_REG_OUTPUT   0x01
#define PCA_REG_POLARITY 0x02
#define PCA_REG_CONFIG   0x03       // 0 = output, 1 = input

// ADS1115 for the current inputs
const uint8_t ADS_CH[4] = { 0, 1, 2, 3 };   // ADS input of X-MX4-CI AIN1..AIN4 (datasheet block diagram)
#define ADS_REG_CONV    0x00
#define ADS_REG_CONFIG  0x01
#define ADS_LSB_V       0.000125f   // 125 uV per count at +/-4.096 V
#define ADS_CONV_MS     10          // one conversion at 128 SPS takes 7.8 ms
#define ADS_TIMEOUT_MS  40          // give up waiting for a conversion
#define ADS_MAX_FAILS   3           // consecutive I2C failures before the channels are reported as not readable
#define PCA_MAX_FAILS   3

#define REG_DI         0
#define REG_DI_MASK    4
#define REG_DO         5
#define REG_DO_MASK    9
#define REG_MA         10
#define REG_RAW        14
#define REG_ASTATUS    18
#define REG_HEARTBEAT  22
#define REG_PCA        23
#define REG_COUNT      24
#define REG_W_FIRST    5            // registers 5-9 can be written
#define REG_W_END      10
#define NO_COMM        65535

uint16_t regs[REG_COUNT];
EthernetServer server(MODBUS_PORT);
uint32_t lastPoll = 0;
uint32_t lastDi = 0;
uint32_t lastRequest = 0;

// ---- Digital section: PCA9538 ----
uint8_t pcaAddr = PCA_ADDR;
bool    pcaFound = false;
uint8_t pcaFails = 0;

bool pcaWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(pcaAddr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool pcaRead(uint8_t reg, uint8_t &val) {
  Wire.beginTransmission(pcaAddr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint8_t)pcaAddr, (uint8_t)1) != 1) {
    while (Wire.available()) Wire.read();
    return false;
  }
  val = Wire.read();
  return true;
}

// PCA9538 output byte for the output state registers
uint8_t outputByte(const uint16_t *st) {
  uint8_t b = 0;
  for (int i = 0; i < 4; i++) if (st[i]) b |= (1 << DO_BIT[i]);
  return b;
}

// Direction byte: the four output bits are outputs (0), every other pin is an input (1)
uint8_t configByte() {
  uint8_t c = 0xFF;
  for (int i = 0; i < 4; i++) c &= ~(1 << DO_BIT[i]);
  return c;
}

// Make the module match the given output states. Output register first, then direction,
// so no output switches while the pins are still inputs.
bool pcaSetup(const uint16_t *st) {
  return pcaWrite(PCA_REG_OUTPUT, outputByte(st)) &&
         pcaWrite(PCA_REG_POLARITY, 0x00) &&
         pcaWrite(PCA_REG_CONFIG, configByte());
}

bool i2cProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

// Find the PCA9538: the configured address first, then 0x73-0x70
bool pcaDetect() {
  if (i2cProbe(PCA_ADDR)) { pcaAddr = PCA_ADDR; pcaFound = true; }
  else {
    pcaFound = false;
    for (uint8_t a = 0x73; a >= 0x70; a--) {
      if (i2cProbe(a)) { pcaAddr = a; pcaFound = true; break; }
    }
  }
  pcaFails = 0;
  return pcaFound;
}

void rebuildMask() {
  uint16_t mask = 0;
  for (int i = 0; i < 4; i++) if (regs[REG_DO + i]) mask |= 1 << i;
  regs[REG_DO_MASK] = mask;
}

void clearInputs() {
  for (int i = 0; i < 4; i++) regs[REG_DI + i] = 0;
  regs[REG_DI_MASK] = 0;
}

void pcaFail() {
  if (++pcaFails >= PCA_MAX_FAILS) {
    pcaFound = false;
    regs[REG_PCA] = 0;
    clearInputs();
    Serial.println("X-MX4-CI (PCA9538) not answering on I2C");
  }
}

// Drive the outputs from the state registers. Returns false if the module did not accept it.
bool applyOutputs() {
  bool ok = pcaFound && pcaWrite(PCA_REG_OUTPUT, outputByte(&regs[REG_DO]));
  if (!ok) regs[REG_PCA] = 0;
  return ok;
}

void allOff() {
  for (int i = REG_DO; i < REG_DO + 5; i++) regs[i] = 0;
  applyOutputs();
}

// Called every DI_MS: read the four inputs (an input is ON when its pin reads 0)
void readInputs() {
  if (!pcaFound) return;
  uint8_t in;
  if (!pcaRead(PCA_REG_INPUT, in)) { pcaFail(); return; }
  pcaFails = 0;
  uint16_t mask = 0;
  for (int i = 0; i < 4; i++) {
    uint16_t on = ((in >> DI_BIT[i]) & 1) ? 0 : 1;
    regs[REG_DI + i] = on;
    if (on) mask |= 1 << i;
  }
  regs[REG_DI_MASK] = mask;
}

// Once per poll cycle: is the module there and still set up with the expected pattern?
// If it was reset (for example a power dip) set it up again from the state registers.
void checkModule() {
  if (!pcaFound && pcaDetect()) {
    Serial.print("X-MX4-CI digital section (PCA9538) found at 0x");
    Serial.println(pcaAddr, HEX);
    pcaSetup(&regs[REG_DO]);
  }
  if (!pcaFound) { regs[REG_PCA] = 0; return; }
  uint8_t cfg = 0xFF, out = 0xFF;
  bool ok = pcaRead(PCA_REG_CONFIG, cfg) && pcaRead(PCA_REG_OUTPUT, out);
  if (ok && (cfg != configByte() || out != outputByte(&regs[REG_DO]))) {
    Serial.println("X-MX4-CI digital section setup lost, setting it up again");
    ok = pcaSetup(&regs[REG_DO]);
  }
  regs[REG_PCA] = ok ? 1 : 0;
}

// ---- Analog section: ADS1115 ----
uint8_t adsAddr = ADS_ADDR;
bool    adsFound = false;
uint8_t adsFails = 0;
enum { ST_IDLE, ST_WAIT };
uint8_t  adcState = ST_IDLE;
uint8_t  adcCh = 0;                 // index 0-3 of the channel being converted
uint32_t adcStart = 0;
int32_t  adcSum[4];
uint8_t  adcCnt[4];

bool adsWrite16(uint8_t reg, uint16_t val) {
  Wire.beginTransmission(adsAddr);
  Wire.write(reg);
  Wire.write((uint8_t)(val >> 8));
  Wire.write((uint8_t)(val & 0xFF));
  return Wire.endTransmission() == 0;
}

bool adsRead16(uint8_t reg, uint16_t &val) {
  Wire.beginTransmission(adsAddr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint8_t)adsAddr, (uint8_t)2) != 2) {
    while (Wire.available()) Wire.read();
    return false;
  }
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();
  val = ((uint16_t)hi << 8) | lo;
  return true;
}

// Single-shot conversion, single-ended input, +/-4.096 V (PGA = 001), 128 SPS, comparator off
uint16_t adsConfig(uint8_t adsChannel) {
  return 0x8000 | (0x4000 | ((uint16_t)adsChannel << 12)) | 0x0200 | 0x0100 | 0x0080 | 0x0003;
}

void clearChannel(int i) {
  adcSum[i] = 0;
  adcCnt[i] = 0;
}

void setChannelsNoComm() {
  for (int i = 0; i < 4; i++) {
    regs[REG_MA + i]      = NO_COMM;
    regs[REG_RAW + i]     = 0;
    regs[REG_ASTATUS + i] = NO_COMM;
    clearChannel(i);
  }
  adcState = ST_IDLE;
}

// Find the ADS1115: the configured address first, then 0x48-0x4B
bool adsDetect() {
  if (i2cProbe(ADS_ADDR)) { adsAddr = ADS_ADDR; adsFound = true; }
  else {
    adsFound = false;
    for (uint8_t a = 0x48; a <= 0x4B; a++) {
      if (i2cProbe(a)) { adsAddr = a; adsFound = true; break; }
    }
  }
  adsFails = 0;
  adcState = ST_IDLE;
  return adsFound;
}

void adsFail() {
  if (++adsFails >= ADS_MAX_FAILS) {
    adsFound = false;
    setChannelsNoComm();
    Serial.println("X-MX4-CI analog section (ADS1115) not answering on I2C");
  } else {
    adcState = ST_IDLE;              // try the same channel again
  }
}

// Average finished: convert the counts to mA and update the registers
void publishChannel(int i) {
  float raw = (float)adcSum[i] / adcCnt[i];
  float mA = raw * MA_PER_COUNT * MA_GAIN[i] + MA_OFFSET[i];
  if (mA < 0) mA = 0;
  long v = lroundf(mA * 100.0f);
  if (v > 65534) v = 65534;
  regs[REG_MA + i]      = (uint16_t)v;
  regs[REG_RAW + i]     = (uint16_t)(int16_t)lroundf(raw);
  regs[REG_ASTATUS + i] = 0;
  clearChannel(i);
}

// Called from loop(): never waits, one small I2C step per call
void adcService() {
  if (!adsFound) return;
  uint32_t now = millis();

  if (adcState == ST_IDLE) {
    if (!adsWrite16(ADS_REG_CONFIG, adsConfig(ADS_CH[adcCh]))) { adsFail(); return; }
    adcStart = now;
    adcState = ST_WAIT;
    return;
  }

  if (now - adcStart < ADS_CONV_MS) return;
  uint16_t cfg;
  if (!adsRead16(ADS_REG_CONFIG, cfg)) { adsFail(); return; }
  if (!(cfg & 0x8000)) {             // conversion not finished yet
    if (now - adcStart > ADS_TIMEOUT_MS) adsFail();
    return;
  }
  uint16_t conv;
  if (!adsRead16(ADS_REG_CONV, conv)) { adsFail(); return; }

  adsFails = 0;
  adcSum[adcCh] += (int16_t)conv;
  if (++adcCnt[adcCh] >= AVG_SAMPLES) publishChannel(adcCh);
  adcCh = (adcCh + 1) & 3;
  adcState = ST_IDLE;
}

// ---- Registers written over Modbus ----
// Check a value for a register. Returns false if it is not allowed.
bool valueOk(uint16_t addr, uint16_t value) {
  if (addr >= REG_DO && addr < REG_DO_MASK) return value <= 1;
  if (addr == REG_DO_MASK)                  return value <= 15;
  return false;
}

// Store a value (already checked) in a register
void storeValue(uint16_t addr, uint16_t value) {
  if (addr == REG_DO_MASK) {
    for (int i = 0; i < 4; i++) regs[REG_DO + i] = (value >> i) & 1;
  } else {
    regs[addr] = value;
  }
  rebuildMask();
}

// Once per poll cycle
void pollModule() {
  regs[REG_HEARTBEAT]++;
  checkModule();
  if (!adsFound && adsDetect()) {
    Serial.print("X-MX4-CI analog section (ADS1115) found at 0x");
    Serial.println(adsAddr, HEX);
  }
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  Serial.print(" | DI ");
  for (int i = 0; i < 4; i++) Serial.print(regs[REG_DI + i] ? "1" : "0");
  Serial.print(" | DO ");
  for (int i = 0; i < 4; i++) Serial.print(regs[REG_DO + i] ? "1" : "0");
  for (int i = 0; i < 4; i++) {
    Serial.print(" | CH");
    Serial.print(i + 1);
    Serial.print(" ");
    if (regs[REG_ASTATUS + i] == 0) {
      Serial.print(regs[REG_MA + i] / 100.0f, 2);
      Serial.print(" mA");
    } else {
      Serial.print("NO COMM");
    }
  }
  Serial.print(" | digital ");
  Serial.println(regs[REG_PCA] ? "OK" : "NOT RESPONDING");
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
    if (addr < REG_W_FIRST || addr >= REG_W_END) { sendException(c, req, 0x02); return; }
    if (!valueOk(addr, value))       { sendException(c, req, 0x03); return; }
    uint16_t saved[REG_W_END - REG_W_FIRST];
    memcpy(saved, &regs[REG_W_FIRST], sizeof(saved));
    storeValue(addr, value);
    if (!applyOutputs()) {           // the module did not accept it: undo and report
      memcpy(&regs[REG_W_FIRST], saved, sizeof(saved));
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
    if (addr < REG_W_FIRST || addr + qty > REG_W_END) { sendException(c, req, 0x02); return; }
    for (uint16_t i = 0; i < qty; i++) {                 // check everything first, then write
      uint16_t v = (req[13 + 2 * i] << 8) | req[14 + 2 * i];
      if (!valueOk(addr + i, v))     { sendException(c, req, 0x03); return; }
    }
    uint16_t saved[REG_W_END - REG_W_FIRST];
    memcpy(saved, &regs[REG_W_FIRST], sizeof(saved));
    for (uint16_t i = 0; i < qty; i++) {
      uint16_t v = (req[13 + 2 * i] << 8) | req[14 + 2 * i];
      storeValue(addr + i, v);
    }
    if (!applyOutputs()) {           // the module did not accept it: undo and report
      memcpy(&regs[REG_W_FIRST], saved, sizeof(saved));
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
  setChannelsNoComm();
  if (pcaDetect()) regs[REG_PCA] = pcaSetup(&regs[REG_DO]) ? 1 : 0;
  adsDetect();

  Serial.begin(115200);
  delay(2000);
  Serial.println("NORVI X1 + X-MX4-CI Modbus TCP server");
  if (pcaFound) {
    Serial.print("Digital section (PCA9538) found at 0x");
    Serial.println(pcaAddr, HEX);
  } else {
    Serial.println("Digital section (PCA9538) NOT FOUND at 0x70-0x73 (check the module and the DIP switches)");
  }
  if (adsFound) {
    Serial.print("Analog section (ADS1115) found at 0x");
    Serial.println(adsAddr, HEX);
  } else {
    Serial.println("Analog section (ADS1115) NOT FOUND at 0x48-0x4B (check the module and the DIP switches)");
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

  if (COMM_TIMEOUT_MS > 0 && regs[REG_DO_MASK] != 0 && millis() - lastRequest > COMM_TIMEOUT_MS) {
    allOff();                        // no Modbus traffic: fail safe
    Serial.println("Modbus timeout: all outputs OFF");
  }

  if (millis() - lastDi >= DI_MS) {
    lastDi = millis();
    readInputs();
  }

  adcService();

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    pollModule();
    printStatus();
  }
}
