# Example: NORVI X1 + X-Q4 Output Control with PWM and Solenoid Valve

## What this does
Controls TR4 as a digital ON/OFF output and TR3 as a PWM-dimming output. The TFT touchscreen provides a TR4 toggle, a TR3 slider and 0%, 25%, 50% and 100% presets. A three-colour stack light indicates system status: GREEN when either output is active, ORANGE when both outputs are inactive for up to one minute, and RED after more than one minute of inactivity. TR3 uses 1 kHz, 8-bit PWM with square-law dimming enabled by default.

## Hardware required
- CPU board: NORVI X1 ESP32-S3
- Expansion module: NORVI X-Q4 output module
- TFT display: ST7789, 240 × 320
- Touch controller: CST816S (I2C address `0x15`)
- Wiring / pin map (from firmware `#define`s):

| Signal | GPIO |
|---|---|
| I2C SDA | 8 |
| I2C SCL | 9 |
| SPI MISO | 13 |
| SPI MOSI | 11 |
| SPI SCLK | 12 |
| TFT Display CS | 45 |
| TFT Display DC | 46 |
| TFT Display RST | 47 |
| TR4 digital output (internal `TR2`) | 35 |
| TR3 PWM output | 41 |

## Libraries required
| Library | Version |
|---|---|
| Arduino core (`Arduino.h`, `Wire`, `SPI`) | ESP32 Arduino core 2.x or 3.x |
| LovyanGFX | Installed library |

**Arduino IDE Board/Tools settings:**
Use the ESP32-S3 board configuration appropriate for the NORVI X1. The sketch includes compatibility handling for ESP32 Arduino core 2.x and 3.x LEDC PWM APIs.

## Full Sketch
```cpp
// ============================================================
// NORVI X1 + X-Q4 : TR4 ON/OFF + TR3 PWM dimming + stack light
//
//   TR4 (GPIO 35) -> ON / OFF touch button
//   TR3 (GPIO 41) -> PWM dimming (touch slider + presets)
//
//   Stack light on the display:
//       GREEN  (Online)  = TR4 ON and/or TR3 > 0%
//       ORANGE (Idle)    = TR4 and TR3 both not working
//       RED    (Offline) = idle for more than 1 minute
//
//   The idle timer starts when both outputs turn off.
//   Turning TR4 ON or raising TR3 puts the state back to Online.
//
// Touch controller: CST816S on I2C (SDA 8, SCL 9, addr 0x15)
// Logic HIGH = output ON (same as the X-Q4 test code).
// ============================================================

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>

#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ---------------- DISPLAY ----------------

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 _panel;
  lgfx::Bus_SPI      _bus;
public:
  LGFX(void) {
    {
      auto c = _bus.config();
      c.spi_host    = SPI2_HOST;
      c.spi_mode    = 0;
      c.freq_write  = 27000000;
      c.freq_read   = 16000000;
      c.spi_3wire   = false;
      c.use_lock    = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk    = 12;
      c.pin_mosi    = 11;
      c.pin_miso    = 13;
      c.pin_dc      = 46;
      _bus.config(c);
      _panel.setBus(&_bus);
    }
    {
      auto c = _panel.config();
      c.pin_cs   = 45;
      c.pin_rst  = 47;
      c.pin_busy = -1;
      c.panel_width  = 240;
      c.panel_height = 320;
      c.offset_x = 0;
      c.offset_y = 0;
      c.offset_rotation = 0;
      c.readable   = false;
      c.invert     = true;
      c.rgb_order  = false;
      c.dlen_16bit = false;
      c.bus_shared = true;
      _panel.config(c);
    }
    setPanel(&_panel);
  }
};

LGFX tft;

// ---------------- PINS ----------------

#define SDA  8
#define SCL  9
#define MISO 13
#define MOSI 11
#define SCLK 12

#define TR2 35   // ON / OFF output
#define TR3 41   // PWM output

// ---------------- SETTINGS ----------------

const uint32_t IDLE_TIMEOUT_MS = 60UL * 1000UL;   // idle for 1 minute -> Offline

// ---------------- TOUCH (CST816S) ----------------

#define TOUCH_ADDR 0x15

// If touches land in the wrong place, change these (see serial output)
#define TOUCH_SWAP_XY 0
#define TOUCH_FLIP_X  0
#define TOUCH_FLIP_Y  0
#define TOUCH_DEBUG   1

void touchInit() {
  Wire.beginTransmission(TOUCH_ADDR);   // disable auto-sleep
  Wire.write(0xFE);
  Wire.write(0x01);
  Wire.endTransmission();
}

bool readTouch(int &x, int &y) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)6) != 6) return false;

  Wire.read();                         // gesture
  uint8_t fingers = Wire.read();
  uint8_t xh = Wire.read();
  uint8_t xl = Wire.read();
  uint8_t yh = Wire.read();
  uint8_t yl = Wire.read();

  if (fingers == 0) return false;

  int rx = ((xh & 0x0F) << 8) | xl;
  int ry = ((yh & 0x0F) << 8) | yl;

#if TOUCH_DEBUG
  static int lastRx = -1, lastRy = -1;
  if (abs(rx - lastRx) > 20 || abs(ry - lastRy) > 20) {
    Serial.printf("touch raw x=%d y=%d\n", rx, ry);
    lastRx = rx; lastRy = ry;
  }
#endif

#if TOUCH_SWAP_XY
  int t = rx; rx = ry; ry = t;
#endif
#if TOUCH_FLIP_X
  rx = 239 - rx;
#endif
#if TOUCH_FLIP_Y
  ry = 319 - ry;
#endif

  x = rx;
  y = ry;
  return true;
}

// ---------------- PWM (TR3) ----------------

const uint32_t PWM_FREQ = 1000;   // 1 kHz
const uint8_t  PWM_RES  = 8;      // 0..255
#define USE_GAMMA 1               // 1 = smooth visual dimming, 0 = duty = percent

void pwmInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(TR3, PWM_FREQ, PWM_RES);
#else
  ledcSetup(0, PWM_FREQ, PWM_RES);
  ledcAttachPin(TR3, 0);
#endif
}

void pwmWrite(uint8_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(TR3, duty);
#else
  ledcWrite(0, duty);
#endif
}

// ---------------- STATE ----------------

bool tr2On = false;
int  pwmPct = 0;

uint32_t idleSince = 0;        // when both outputs last became inactive
bool wasActive = false;

// Stack light states: 0 = RED, 1 = ORANGE, 2 = GREEN
#define LIGHT_RED    0
#define LIGHT_ORANGE 1
#define LIGHT_GREEN  2

int cTr2 = -1, cPwm = -1, cLight = -1;

int calcLight() {
  bool active = tr2On || (pwmPct > 0);

  if (active) {
    wasActive = true;
    return LIGHT_GREEN;                       // Online
  }

  if (wasActive) {                            // just went inactive: start idle timer
    wasActive = false;
    idleSince = millis();
  }

  if (millis() - idleSince > IDLE_TIMEOUT_MS) return LIGHT_RED;   // Offline
  return LIGHT_ORANGE;                                            // Idle
}

// ---------------- COLORS ----------------

uint16_t COL_BG, COL_HEADER, COL_PANEL, COL_GREY, COL_TEXT, COL_LABEL;
uint16_t COL_GREEN, COL_AMBER, COL_ORANGE, COL_RED;

void initColors() {
  COL_BG     = tft.color565(10, 12, 18);
  COL_HEADER = tft.color565(0, 70, 130);
  COL_PANEL  = tft.color565(32, 36, 46);
  COL_GREY   = tft.color565(70, 74, 84);
  COL_TEXT   = tft.color565(240, 240, 240);
  COL_LABEL  = tft.color565(140, 148, 165);
  COL_GREEN  = tft.color565(0, 210, 80);
  COL_AMBER  = tft.color565(255, 170, 0);    // PWM bar
  COL_ORANGE = tft.color565(255, 105, 0);    // stack light
  COL_RED    = tft.color565(255, 40, 40);
}

// Dim version of a colour for an unlit lamp
uint16_t dimColor(uint8_t r, uint8_t g, uint8_t b) {
  return tft.color565(30 + (r - 30) / 8, 30 + (g - 30) / 8, 30 + (b - 30) / 8);
}

// ---------------- LAYOUT ----------------

// Stack light (left)
const int STACK_X = 56;
const int LAMP_Y_RED = 82, LAMP_Y_ORANGE = 134, LAMP_Y_GREEN = 186;
const int LAMP_R = 22;

// Right column
const int BX = 108, BW = 124;

// TR2 button
const int TR2_Y = 44, TR2_H = 56;

// TR3 panel
const int PY = 112, PH = 198;
const int SLD_X = 124, SLD_W = 96, SLD_Y = 216, SLD_H = 16;
const int SLD_ZONE_Y0 = 200, SLD_ZONE_Y1 = 246;
const int PRE_W = 54, PRE_H = 24;
const int PRE_VAL[4] = { 0, 25, 50, 100 };
int preX(int i) { return BX + 4 + (i % 2) * 58; }
int preY(int i) { return 256 + (i / 2) * 28; }

void txt(int x, int y, const char* s, lgfx::textdatum_t datum,
         const lgfx::IFont* font, uint16_t color) {
  tft.setFont(font);
  tft.setTextColor(color);
  tft.setTextDatum(datum);
  tft.drawString(s, x, y);
}

// ---------------- DRAWING ----------------

void drawStackLight(int s) {
  uint16_t r = (s == LIGHT_RED)    ? COL_RED    : dimColor(255, 40, 40);
  uint16_t o = (s == LIGHT_ORANGE) ? COL_ORANGE : dimColor(255, 105, 0);
  uint16_t g = (s == LIGHT_GREEN)  ? COL_GREEN  : dimColor(0, 210, 80);

  tft.fillCircle(STACK_X, LAMP_Y_RED,    LAMP_R, r);
  tft.fillCircle(STACK_X, LAMP_Y_ORANGE, LAMP_R, o);
  tft.fillCircle(STACK_X, LAMP_Y_GREEN,  LAMP_R, g);

  tft.drawCircle(STACK_X, LAMP_Y_RED,    LAMP_R + 1, COL_GREY);
  tft.drawCircle(STACK_X, LAMP_Y_ORANGE, LAMP_R + 1, COL_GREY);
  tft.drawCircle(STACK_X, LAMP_Y_GREEN,  LAMP_R + 1, COL_GREY);

  // Status word under the stack light
  const char* word;
  uint16_t col;
  if (s == LIGHT_RED)         { word = "Offline"; col = COL_RED; }
  else if (s == LIGHT_ORANGE) { word = "Idle";    col = COL_ORANGE; }
  else                        { word = "Online";  col = COL_GREEN; }

  tft.fillRect(4, 248, 104, 30, COL_BG);
  txt(STACK_X, 262, word, lgfx::textdatum_t::middle_center,
      &fonts::FreeSansBold9pt7b, col);
}

void drawTr2() {
  uint16_t col = tr2On ? COL_GREEN : COL_GREY;

  tft.fillRoundRect(BX, TR2_Y, BW, TR2_H, 10, COL_PANEL);
  tft.drawRoundRect(BX, TR2_Y, BW, TR2_H, 10, col);

  txt(BX + 12, TR2_Y + TR2_H / 2, "TR4", lgfx::textdatum_t::middle_left,
      &fonts::FreeSansBold12pt7b, COL_TEXT);

  tft.fillRoundRect(BX + 64, TR2_Y + 11, 54, 34, 17, col);
  txt(BX + 91, TR2_Y + TR2_H / 2, tr2On ? "ON" : "OFF",
      lgfx::textdatum_t::middle_center, &fonts::FreeSansBold9pt7b,
      tr2On ? COL_BG : COL_TEXT);
}

void drawPwmStatic() {
  tft.fillRoundRect(BX, PY, BW, PH, 10, COL_PANEL);
  txt(BX + 10, PY + 16, "TR3  PWM", lgfx::textdatum_t::middle_left,
      &fonts::FreeSansBold9pt7b, COL_LABEL);
}

void drawPresets() {
  for (int i = 0; i < 4; i++) {
    bool sel = (pwmPct == PRE_VAL[i]);
    tft.fillRoundRect(preX(i), preY(i), PRE_W, PRE_H, 6, sel ? COL_AMBER : COL_GREY);
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", PRE_VAL[i]);
    txt(preX(i) + PRE_W / 2, preY(i) + PRE_H / 2, buf,
        lgfx::textdatum_t::middle_center, &fonts::FreeSans9pt7b,
        sel ? COL_BG : COL_TEXT);
  }
}

void drawPwmDynamic() {
  // Percentage
  tft.fillRect(BX + 4, PY + 32, BW - 8, 50, COL_PANEL);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", pwmPct);
  txt(BX + BW / 2, PY + 58, buf, lgfx::textdatum_t::middle_center,
      &fonts::FreeSansBold18pt7b, COL_AMBER);

  // Slider
  tft.fillRect(BX + 2, SLD_ZONE_Y0, BW - 4, SLD_ZONE_Y1 - SLD_ZONE_Y0, COL_PANEL);
  tft.fillRoundRect(SLD_X, SLD_Y, SLD_W, SLD_H, 8, COL_GREY);

  int w = SLD_W * pwmPct / 100;
  if (w > 0) {
    tft.fillRoundRect(SLD_X, SLD_Y, max(w, (int)SLD_H), SLD_H, 8, COL_AMBER);
  }
  tft.fillCircle(SLD_X + w, SLD_Y + SLD_H / 2, 11, COL_TEXT);

  drawPresets();
}

void drawStaticUI() {
  tft.fillScreen(COL_BG);

  tft.fillRect(0, 0, 240, 34, COL_HEADER);
  txt(120, 17, "NORVI X-Q4 OUTPUTS", lgfx::textdatum_t::middle_center,
      &fonts::FreeSansBold9pt7b, COL_TEXT);

  // Stack light body
  tft.fillRoundRect(STACK_X - 26, 42, 52, 14, 5, COL_GREY);                   // cap
  int ys[3] = { LAMP_Y_RED, LAMP_Y_ORANGE, LAMP_Y_GREEN };
  for (int i = 0; i < 3; i++) {
    tft.fillRoundRect(STACK_X - 28, ys[i] - 26, 56, 52, 8, COL_PANEL);        // housing
  }
  tft.fillRect(STACK_X - 8, 212, 16, 14, COL_GREY);                           // pole
  tft.fillRoundRect(STACK_X - 26, 224, 52, 10, 4, COL_GREY);                  // base

  drawPwmStatic();
}

void updateDisplay() {
  if (cTr2 != (int)tr2On) {
    cTr2 = tr2On;
    drawTr2();
  }
  if (cPwm != pwmPct) {
    cPwm = pwmPct;
    drawPwmDynamic();
  }

  int light = calcLight();
  if (cLight != light) {
    cLight = light;
    drawStackLight(light);
    Serial.printf("Stack light: %s\n",
                  light == LIGHT_RED ? "OFFLINE (red)" : light == LIGHT_ORANGE ? "IDLE (orange)" : "ONLINE (green)");
  }
}

// ---------------- OUTPUT CONTROL ----------------

void setTr2(bool on) {
  tr2On = on;
  digitalWrite(TR2, on ? HIGH : LOW);
  Serial.printf("TR4 : %s\n", on ? "ON" : "OFF");
}

void setPwm(int pct) {
  pct = constrain(pct, 0, 100);
  if (pct == pwmPct) return;
  pwmPct = pct;
#if USE_GAMMA
  pwmWrite((uint8_t)((pct * pct * 255UL) / 10000UL));
#else
  pwmWrite((uint8_t)(pct * 255UL / 100UL));
#endif
  Serial.printf("TR3 PWM : %d%%\n", pct);
}

// ---------------- TOUCH HANDLING ----------------

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

bool touchDown = false;
bool dragging = false;
uint8_t missCount = 0;
uint32_t lastAction = 0;

void sliderFromX(int x) {
  setPwm(((x - SLD_X) * 100) / SLD_W);
}

void onTouchDown(int x, int y) {
  if (inRect(x, y, BX, TR2_Y, BW, TR2_H)) {
    if (millis() - lastAction > 150) {
      setTr2(!tr2On);
      lastAction = millis();
    }
    return;
  }

  for (int i = 0; i < 4; i++) {
    if (inRect(x, y, preX(i), preY(i), PRE_W, PRE_H)) {
      setPwm(PRE_VAL[i]);
      return;
    }
  }

  if (inRect(x, y, BX, SLD_ZONE_Y0, BW, SLD_ZONE_Y1 - SLD_ZONE_Y0)) {
    dragging = true;
    sliderFromX(x);
  }
}

void handleTouch() {
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 15) return;
  lastPoll = millis();

  int x, y;
  if (readTouch(x, y)) {
    missCount = 0;
    if (!touchDown) {
      touchDown = true;
      onTouchDown(x, y);
    } else if (dragging) {
      sliderFromX(x);
    }
  } else if (touchDown) {
    if (++missCount >= 3) {           // a few empty reads = release
      touchDown = false;
      dragging = false;
      missCount = 0;
    }
  }
}

// ---------------- SETUP / LOOP ----------------

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("NORVI X1 + X-Q4 : TR4 / TR3 + stack light");

  Wire.begin(SDA, SCL);
  Wire.setClock(400000);

  pinMode(TR2, OUTPUT);
  digitalWrite(TR2, LOW);
  pwmInit();
  pwmWrite(0);

  SPI.begin(SCLK, MISO, MOSI);
  delay(100);

  tft.init();                // also resets the touch controller (shared RST)
  tft.setRotation(0);
  delay(100);

  touchInit();
  initColors();
  idleSince = millis();
  drawStaticUI();
}

void loop() {
  handleTouch();
  updateDisplay();
}
```

## Expected Output
On the Serial Monitor (115200 baud):
- `NORVI X1 + X-Q4 : TR4 / TR3 + stack light`
- `TR4 : ON` / `TR4 : OFF` when the TR4 touch control is used
- `TR3 PWM : 0%` through `TR3 PWM : 100%` when the slider or presets change
- `Stack light: ONLINE (green)`, `IDLE (orange)` or `OFFLINE (red)` when the status changes
- Touch coordinates are printed when touch debugging is enabled.

On the TFT display: `NORVI X-Q4 OUTPUTS`, the three-colour status stack light, the TR4 ON/OFF control, and the TR3 PWM percentage, slider and presets.

## Common Issues
| Symptom | Likely Cause | Fix |
|---|---|---|
| Display blank | Incorrect SPI pin mapping or display configuration | Check the SPI and ST7789 pin definitions in the `LGFX` class |
| Touch position is incorrect | Touch coordinate orientation differs | Adjust `TOUCH_SWAP_XY`, `TOUCH_FLIP_X` or `TOUCH_FLIP_Y` |
| PWM output does not respond | Incorrect output wiring or PWM pin assignment | Verify TR3 wiring and GPIO 41 configuration |
| PWM brightness is not linear | Square-law dimming is enabled | Set `USE_GAMMA` to `0` for linear duty mapping |
| Stack light changes unexpectedly | Status is determined from commanded output states | Check TR4 state, TR3 percentage and `IDLE_TIMEOUT_MS` |

