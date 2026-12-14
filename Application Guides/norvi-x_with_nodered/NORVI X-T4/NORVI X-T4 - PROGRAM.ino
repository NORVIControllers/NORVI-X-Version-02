/*
  NORVI X1 (CPU-ESPS3-X1) + X-T4 -> Modbus TCP server
  Port 502, unit ID 1, function codes 03 and 04, addresses are 0-based.

  Addr   Content                         Notes
  0-3    Temperature CH1..CH4            signed 16-bit, /10 = degC, -32768 = no valid reading
  4-7    Thermistor resistance CH1..CH4  unsigned 16-bit, x10 = ohm (1000 = 10 kohm), 65535 = no valid reading
  8-11   Voltage at the ADC CH1..CH4     mV (unsigned), 65535 = channel not readable
  12-15  Status CH1..CH4                 0 = OK, 1 = OPEN (no sensor / wire break), 2 = SHORT, 65535 = ADS1115 not answering
  16     Heartbeat                       +1 every poll cycle

  The X-T4 has an ADS1115 16-bit ADC on I2C (SDA = IO8, SCL = IO9) and four 2-wire 10 kohm NTC thermistor
  inputs (R25 = 10 kohm, B = about 3950 K, datasheet). The thermistor is read as a voltage divider with a fixed
  10 kohm resistor to AGND (datasheet block diagram, drawn on one channel only). The sketch ASSUMES the divider
  is  3.3 V -- thermistor (TM+ to TM-) -- ADC input -- 10 kohm -- AGND, so that
      V = VREF x R_FIXED / (R_FIXED + Rt)     and     Rt = R_FIXED x (VREF - V) / V
  and then converts Rt to degC with the Beta equation:  1/T = 1/T0 + ln(Rt/R0) / B.
  NOT yet checked on hardware: which side of the divider the thermistor is on, the 3.3 V reference, the 10 kohm
  value on all four channels and the order AIN1..AIN4 = ADS1115 AIN0..AIN3 all come from the datasheet block
  diagram and user guide text, which do not give the circuit in detail. Test with fixed resistors first
  (see the test checklist): 10 kohm must read 25.0 degC, 1 kohm about 87.8 degC. If the readings run the wrong
  way, set THERMISTOR_HIGH_SIDE to false. Correct small errors with VREF_V, R_FIXED and T_OFFSET_C.
  The ADC runs at +/-4.096 V full scale (125 uV per count): the input never goes above the 3.3 V supply.
  I2C address: the user guide says the ADS1115 is at 0x48 (DIP switch 4 ON) and lists 0x48-0x4B for the DIP
  switch settings (one switch ON). The sketch tries ADS_ADDR first, then scans 0x48-0x4B. The sketch reads ONE
  ADS1115: if an X-AI4 or X-AV4 (also an ADS1115 at 0x48-0x4B) is on the same bus, give the modules different addresses.
  Arduino IDE: USB CDC On Boot "Enabled", Flash Size 16MB, PSRAM "QSPI PSRAM" (as in the X-T4 user guide).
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

#define ADS_ADDR      0x48          // ADS1115 address tried first (0x48-0x4B are scanned if it does not answer)
#define AVG_SAMPLES   8             // conversions averaged per channel before the registers update
#define POLL_MS       1000          // heartbeat, ADC re-detection and Serial print period

#define THERMISTOR_HIGH_SIDE true   // true  = 3.3 V -- thermistor -- ADC input -- fixed resistor -- AGND (assumed)
                                    // false = 3.3 V -- fixed resistor -- ADC input -- thermistor -- AGND
#define VREF_V        3.3f          // supply of the divider (datasheet: ADC power supply 3.3 V)
#define R_FIXED       10000.0f      // fixed resistor of the divider in ohm (datasheet diagram: 10 kohm)
#define R_NOMINAL     10000.0f      // thermistor resistance at T_NOMINAL_C (R25 = 10 kohm)
#define T_NOMINAL_C   25.0f
#define B_VALUE       3950.0f       // thermistor B value in K (datasheet: approx. 3950 K)
const float T_OFFSET_C[4] = { 0.0f, 0.0f, 0.0f, 0.0f };   // per-channel correction in degC, added to the result

#define V_OPEN_MV     30            // ADC voltage (mV) below this = wire break (HIGH_SIDE) or short (not HIGH_SIDE)
#define V_SHORT_MV    3250          // ADC voltage (mV) above this = short (HIGH_SIDE) or wire break (not HIGH_SIDE)
// -----------------------

// X1 pins
#define SDA_PIN  8
#define SCL_PIN  9
#define ETH_SCK  12
#define ETH_MISO 13
#define ETH_MOSI 11
#define ETH_CS   1
#define ETH_RST  2

// ADS1115 input for X-T4 channel 1..4 (ADS AIN0..AIN3, from the datasheet block diagram, not yet checked on hardware)
const uint8_t ADS_CH[4] = { 0, 1, 2, 3 };

// ADS1115 registers and settings
#define ADS_REG_CONV    0x00
#define ADS_REG_CONFIG  0x01
#define ADS_LSB_V       0.000125f   // 125 uV per count at +/-4.096 V
#define ADS_CONV_MS     10          // one conversion at 128 SPS takes 7.8 ms
#define ADS_TIMEOUT_MS  40          // give up waiting for a conversion
#define ADS_MAX_FAILS   3           // consecutive I2C failures before the channels are reported as not readable

#define REG_TEMP       0
#define REG_RES        4
#define REG_MV         8
#define REG_STATUS     12
#define REG_HEARTBEAT  16
#define REG_COUNT      17
#define NO_COMM        65535
#define NO_TEMP        0x8000       // -32768 as a register value
#define ST_OK_CODE     0
#define ST_OPEN_CODE   1
#define ST_SHORT_CODE  2

uint16_t regs[REG_COUNT];
EthernetServer server(MODBUS_PORT);
uint32_t lastPoll = 0;

// ---- X-T4 over I2C (ADS1115) ----
uint8_t adsAddr = ADS_ADDR;
bool    adsFound = false;
uint8_t adsFails = 0;
enum { ST_IDLE, ST_WAIT };
uint8_t  adcState = ST_IDLE;
uint8_t  adcCh = 0;                 // index 0-3 of the X-T4 channel being converted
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

bool adsProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void clearChannel(int i) {
  adcSum[i] = 0;
  adcCnt[i] = 0;
}

void setChannelInvalid(int i, uint16_t status) {
  regs[REG_TEMP + i]   = NO_TEMP;
  regs[REG_RES + i]    = NO_COMM;
  regs[REG_STATUS + i] = status;
}

void setChannelsNoComm() {
  for (int i = 0; i < 4; i++) {
    setChannelInvalid(i, NO_COMM);
    regs[REG_MV + i] = NO_COMM;
    clearChannel(i);
  }
  adcState = ST_IDLE;
}

// Find the ADS1115: the configured address first, then 0x48-0x4B
bool adsDetect() {
  if (adsProbe(ADS_ADDR)) { adsAddr = ADS_ADDR; adsFound = true; }
  else {
    adsFound = false;
    for (uint8_t a = 0x48; a <= 0x4B; a++) {
      if (adsProbe(a)) { adsAddr = a; adsFound = true; break; }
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
    Serial.println("X-T4 (ADS1115) not answering on I2C");
  } else {
    adcState = ST_IDLE;              // try the same channel again
  }
}

// Average finished: convert the counts to a voltage, then to resistance and temperature, and update the registers
void publishChannel(int i) {
  float raw = (float)adcSum[i] / adcCnt[i];
  float mV = raw * ADS_LSB_V * 1000.0f;
  if (mV < 0) mV = 0;
  long mvr = lroundf(mV);
  if (mvr > 65534) mvr = 65534;
  regs[REG_MV + i] = (uint16_t)mvr;
  clearChannel(i);

  // Faults first: a wire break pulls the input to AGND (HIGH_SIDE) or to 3.3 V (otherwise), a short does the opposite
  bool low  = (mV < V_OPEN_MV);
  bool high = (mV > V_SHORT_MV) || (mV >= VREF_V * 1000.0f);
  if (low || high) {
    bool open = THERMISTOR_HIGH_SIDE ? low : high;
    setChannelInvalid(i, open ? ST_OPEN_CODE : ST_SHORT_CODE);
    return;
  }

  float v = mV / 1000.0f;
  float rt = THERMISTOR_HIGH_SIDE ? R_FIXED * (VREF_V - v) / v
                                  : R_FIXED * v / (VREF_V - v);
  float tK = 1.0f / (1.0f / (T_NOMINAL_C + 273.15f) + logf(rt / R_NOMINAL) / B_VALUE);
  float tC = tK - 273.15f + T_OFFSET_C[i];

  long t10 = lroundf(tC * 10.0f);
  if (t10 > 32767)  t10 = 32767;
  if (t10 < -32767) t10 = -32767;       // -32768 is reserved for "no valid reading"
  long r10 = lroundf(rt / 10.0f);
  if (r10 > 65534) r10 = 65534;
  if (r10 < 0) r10 = 0;

  regs[REG_TEMP + i]   = (uint16_t)(int16_t)t10;
  regs[REG_RES + i]    = (uint16_t)r10;
  regs[REG_STATUS + i] = ST_OK_CODE;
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

// Once per poll cycle
void pollModule() {
  regs[REG_HEARTBEAT]++;
  if (!adsFound && adsDetect()) {
    Serial.print("X-T4 (ADS1115) found at 0x");
    Serial.println(adsAddr, HEX);
  }
}

void printStatus() {
  Serial.print("HB ");
  Serial.print(regs[REG_HEARTBEAT]);
  for (int i = 0; i < 4; i++) {
    Serial.print(" | CH");
    Serial.print(i + 1);
    Serial.print(" ");
    uint16_t st = regs[REG_STATUS + i];
    if (st == ST_OK_CODE) {
      Serial.print((int16_t)regs[REG_TEMP + i] / 10.0f, 1);
      Serial.print(" C (");
      Serial.print(regs[REG_RES + i] / 100.0f, 2);
      Serial.print(" kohm, ");
      Serial.print(regs[REG_MV + i] / 1000.0f, 3);
      Serial.print(" V)");
    } else if (st == ST_OPEN_CODE) {
      Serial.print("OPEN");
    } else if (st == ST_SHORT_CODE) {
      Serial.print("SHORT");
    } else {
      Serial.print("NO COMM");
    }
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
  Serial.println("NORVI X1 + X-T4 Modbus TCP server");

  for (int i = 0; i < REG_COUNT; i++) regs[i] = 0;
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(50);               // a missing module must not block the loop
  setChannelsNoComm();
  if (adsDetect()) {
    Serial.print("X-T4 (ADS1115) found at 0x");
    Serial.println(adsAddr, HEX);
  } else {
    Serial.println("X-T4 (ADS1115) NOT FOUND at 0x48-0x4B (check the module and the DIP switches)");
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

  adcService();

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    pollModule();
    printStatus();
  }
}
