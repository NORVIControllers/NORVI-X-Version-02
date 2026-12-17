// X-DA8: 230 V supply + contactor output status on the NORVI-XN display
// LovyanGFX ST7789, big-font card layout, blinking DA8 status dot on the right
#include <Wire.h>
#include <SPI.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#define SDA_PIN       8
#define SCL_PIN       9
#define DA8_ADDR      0x73
#define REG_INPUT     0x00

#define CH_SUPPLY     0
#define CH_OUTPUT     1
#define ACTIVE_LEVEL  0
#define RAW_DEBUG     0

#define SCAN_WINDOW_MS  40
#define STABLE_MS       200
#define BLINK_MS        500

// ---- Display pins (NORVI X ST7789) ----
#define TFT_SCLK_PIN  12
#define TFT_MISO_PIN  13
#define TFT_MOSI_PIN  11
#define TFT_DC_PIN    46
#define TFT_CS_PIN    45
#define TFT_RST_PIN   47

class LGFX : public lgfx::LGFX_Device {
  lgfx::Bus_SPI       _bus_instance;
  lgfx::Panel_ST7789  _panel_instance;

public:
  LGFX(void) {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 27000000;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = TFT_SCLK_PIN;
      cfg.pin_mosi    = TFT_MOSI_PIN;
      cfg.pin_miso    = TFT_MISO_PIN;
      cfg.pin_dc      = TFT_DC_PIN;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs           = TFT_CS_PIN;
      cfg.pin_rst          = TFT_RST_PIN;
      cfg.pin_busy         = -1;
      cfg.memory_width     = 240;
      cfg.memory_height    = 320;
      cfg.panel_width      = 240;
      cfg.panel_height     = 320;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = true;
      cfg.invert           = true;
      cfg.rgb_order        = false;
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = true;
      _panel_instance.config(cfg);
    }
    setPanel(&_panel_instance);
  }
};

LGFX tft;

// ---- Palette ----
#define COL_BG        0x0841
#define COL_CARD      0x10A2
#define COL_CARD_EDGE 0x39E7
#define COL_TITLE     0xFFFF
#define COL_SUBTLE    0x8C71
#define COL_GREEN     0x2FE4
#define COL_RED       0xE145
#define COL_ORANGE    0xFD20
#define COL_DOT_OFF   0x39E7

bool readInputs(uint8_t &v) {
  Wire.beginTransmission(DA8_ADDR);
  Wire.write(REG_INPUT);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)DA8_ADDR, (uint8_t)1) != 1) return false;
  v = Wire.read();
  return true;
}

static uint32_t onSince[2]  = {0, 0};
static uint32_t offSince[2] = {0, 0};
static bool     stableOn[2] = {false, false};

bool scanInputs(bool &in1, bool &in2) {
  uint32_t t0 = millis();
  bool seenActive[2]   = {false, false};
  bool seenInactive[2] = {false, false};

  while (millis() - t0 < SCAN_WINDOW_MS) {
    uint8_t v;
    if (!readInputs(v)) return false;

    for (int ch = 0; ch < 2; ch++) {
      bool active = (((v >> ch) & 1) == ACTIVE_LEVEL);
      if (active) seenActive[ch] = true;
      else        seenInactive[ch] = true;
    }
    delayMicroseconds(500);
  }

  uint32_t now = millis();
  for (int ch = 0; ch < 2; ch++) {
    if (seenActive[ch] && !seenInactive[ch]) {
      if (onSince[ch] == 0) onSince[ch] = now;
      offSince[ch] = 0;
      if (now - onSince[ch] >= STABLE_MS) stableOn[ch] = true;
    } else if (seenInactive[ch] && !seenActive[ch]) {
      if (offSince[ch] == 0) offSince[ch] = now;
      onSince[ch] = 0;
      if (now - offSince[ch] >= STABLE_MS) stableOn[ch] = false;
    }
  }

  in1 = stableOn[0];
  in2 = stableOn[1];
  return true;
}

// ---- Header + blinking dot on the right ----
const int HEADER_H = 48;
const int DOT_R = 8;
const int DOT_CX = 240 - DOT_R - 12;   // right side
const int DOT_CY = HEADER_H / 2;

void drawHeaderBase() {
  tft.fillRect(0, 0, tft.width(), HEADER_H, COL_BG);
  tft.setTextDatum(lgfx::textdatum_t::middle_left);
  tft.setFont(&fonts::Font4);
  tft.setTextColor(COL_TITLE, COL_BG);
  tft.drawString("230VAC DA8", 12, HEADER_H / 2);
  tft.drawFastHLine(0, HEADER_H, tft.width(), COL_CARD_EDGE);
}

void drawDot(bool on) {
  uint16_t col = on ? COL_GREEN : COL_DOT_OFF;
  tft.fillCircle(DOT_CX, DOT_CY, DOT_R, col);
}

// ---- Cards ----
void drawCard(int y, const char* title, const char* tag, bool on, bool ok) {
  const int x = 12;
  const int w = tft.width() - 24;
  const int h = 118;
  uint16_t stateCol = !ok ? COL_ORANGE : (on ? COL_GREEN : COL_RED);

  tft.fillRoundRect(x, y, w, h, 12, COL_CARD);
  tft.drawRoundRect(x, y, w, h, 12, COL_CARD_EDGE);

  // Left accent stripe
  tft.fillRoundRect(x, y, 10, h, 6, stateCol);

  // Title
  tft.setTextDatum(lgfx::textdatum_t::top_left);
  tft.setFont(&fonts::Font4);
  tft.setTextColor(COL_TITLE, COL_CARD);
  tft.drawString(title, x + 22, y + 12);

  // Tag — now big
  tft.setFont(&fonts::Font4);
  tft.setTextColor(COL_SUBTLE, COL_CARD);
  tft.drawString(tag, x + 22, y + 56);

  // Big state
  tft.setTextDatum(lgfx::textdatum_t::middle_right);
  tft.setFont(&fonts::Font6);
  tft.setTextColor(stateCol, COL_CARD);
  tft.drawString(!ok ? "N/A" : (on ? "ON" : "OFF"),
                 x + w - 18, y + h / 2 + 6);
}

void drawScreen(bool in1, bool in2, bool ok) {
  tft.startWrite();
  tft.fillScreen(COL_BG);
  drawHeaderBase();
  drawDot(ok);
  drawCard(58,  "SUPPLY",    "IN1", in1, ok);
  drawCard(186, "CONTACTOR", "IN2", in2, ok);
  tft.endWrite();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  tft.init();
  tft.setRotation(0);
  tft.setColorDepth(16);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);
  Wire.setTimeOut(5);
  drawScreen(false, false, true);
}

void loop() {
  static int last = -1;
  static bool dotState = true;
  static uint32_t lastBlink = 0;

  bool in1, in2;
  bool ok = scanInputs(in1, in2);
  int state = !ok ? 4 : ((in1 ? 1 : 0) | (in2 ? 2 : 0));

  if (state != last) {
    last = state;
    drawScreen(in1, in2, ok);
    dotState = true;
    lastBlink = millis();
    if (!ok) Serial.println("DA8 not responding");
    else Serial.printf("Supply: %s | Contactor output: %s\n",
                       in1 ? "ON" : "OFF", in2 ? "ON" : "OFF");
  }

  if (millis() - lastBlink >= BLINK_MS) {
    lastBlink = millis();
    dotState = !dotState;
    drawDot(ok && dotState);
  }

  delay(50);
}