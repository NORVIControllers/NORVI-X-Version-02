

# Example: NORVI X Expansion Module Logger (X-Q16, X-DI16, X-AI4, X-R8, X-RTD4)

## What this does
Runs five NORVI X expansion modules from one I2C bus and monitors them on the onboard TFT, the Serial Monitor and an SD-card error log.

- **Boot:** connects to Wi-Fi (waits up to 45 s), syncs the clock with NTP (waits up to 30 s), and only then mounts the SD card so that `/error_log.csv` and every log line carry a real date and time. If Wi-Fi or NTP fails, timestamps fall back to `UPTIME+Ns`.
- **I2C scheduler:** a FreeRTOS task on core 0 (priority 5) performs **all** I2C traffic in fixed 10 ms slots. A cycle is 6 slots: `RTD4 -> G -> G -> G -> G -> G`, where each group slot `G` runs `DI16 -> AI4 -> Q16 -> R8`. `loop()` on core 1 never touches the I2C bus.
- **X-Q16 (16 outputs) and X-R8 (8 relays):** outputs are written whenever the command value changes, then the pins are read back and compared with the value written. A mismatch or read failure is logged as an error.
- **X-DI16 (16 inputs):** read every group slot; changes are counted and the changed-bit mask is kept.
- **X-AI4 (ADS1115):** single-ended channels, one channel per group slot, pipelined (start a conversion in one slot, read it in the next). Values are raw 16-bit counts (PGA +/-2.048 V, 860 SPS), not volts.
- **X-RTD4:** channel 1 only, PT100. A request is sent in one RTD4 slot and the 24-byte response is read in the next; the CH1 record is CRC-8 checked and gives temperature, resistance and a fault byte.
- **Error log:** errors and info messages go through a 48-entry queue to `/error_log.csv` (append-only, never deleted; columns `timestamp,type,message`). Repeated identical errors are suppressed for 10 s. If the SD card fails, the sketch retries mounting every 10 s.
- **Random activity:** every 1 s a random Q16 bit (0-15) and a random R8 bit (0-7) are toggled, so the outputs visibly show that the code is running.
- **Time:** `dd/mm/yy hh:mm:ss`, from NTP (`pool.ntp.org`, UTC+5:30), resynced every 30 minutes. The DS3231 RTC is not used.
- **TFT monitor:** module ONLINE/CHECK status, active scheduler slot, Q16/R8 command vs feedback, DI16 state, AI4 raw values, RTD CH1 reading, error counters, SD/Wi-Fi/NTP status, uptime and restart countdown (refreshed every 50 ms).
- **Serial (115200 baud) commands:**
  - `R8=0F` sets the R8 outputs (hex, 8 bits)
  - `Q16=00FF` sets the Q16 outputs (hex, 16 bits)
  - `STATUS` prints a full status report

> Note: the sketch is written to restart the ESP32 every 3 hours, but the call `checkAutomaticRestart();` is commented out in `loop()`, so the automatic restart is **currently disabled**. Uncomment that line to enable it. The restart countdown on the display and in `STATUS` still counts down.

> Note: `TEST_SLOW_MODE` (set to 1) stretches each slot to 2 s and inserts 400 ms between the tasks of a group slot, and prints the task order, so the schedule can be watched step by step. The default is 0 (normal 10 ms operation).

## Hardware required
- CPU board: NORVI X-CPU-ESPS3-X1 (ESP32-S3). The pin map below is the same as the X1 board bring-up example.
- Expansion modules on the I2C bus:

| Module | Chip | I2C address | Function in this sketch |
|---|---|---|---|
| X-Q16 | PCA9555 | `0x23` (`Q16_ADDR`; change it if your hardware differs) | 16 outputs, with pin readback |
| X-DI16 | PCA9555 | `0x27` | 16 inputs |
| X-AI4 | ADS1115 | `0x48` | 4 analog channels (raw counts) |
| X-R8 | PCA9538 | `0x73` | 8 relays, with pin readback |
| X-RTD4 | - | `0x3F` | CH1 only, PT100 |

- Onboard peripherals: ST7789 TFT (240 x 320, LovyanGFX) and microSD card (SPI).
- Network: a Wi-Fi access point with internet access, for NTP.
- Wiring / pin map (from the sketch `#define`s and the `LGFX` class):

| Signal | GPIO |
|---|---|
| I2C SDA | 8 |
| I2C SCL | 9 |
| SPI SCLK | 12 |
| SPI MOSI | 11 |
| SPI MISO | 13 |
| TFT CS | 45 |
| TFT DC | 46 |
| TFT RST | 47 |
| SD card CS | 42 |
| X-R8 reset pin (`R8_RESET_PIN`, driven HIGH at boot) | 21 |

> The TFT and the SD card share the SPI bus (`bus_shared = true`). The sketch drives both chip selects HIGH before mounting the SD card, and the SD card runs on its own `SPIClass` at 10 MHz. The I2C bus runs at 100 kHz with a 5 ms timeout.

## Libraries required
| Library | Version |
|---|---|
| Wire (ESP32 core) | 3.x (bundled with core) |
| SPI (ESP32 core) | 3.x (bundled with core) |
| SD (ESP32 core) | 3.x (bundled with core) |
| WiFi (ESP32 core) | 3.x (bundled with core) |
| Preferences (ESP32 core) | 3.x (bundled with core) |
| FreeRTOS, esp_system, esp_random (ESP32 core) | bundled with core |
| LovyanGFX | 1.2.x (1.2.25 is used by the X1 diagnostics example) |

No RTC library is needed. This sketch ignores the DS3231.

**ESP32 Board Package version:** any 3.x version (ESP32 Arduino core 3.x, IDF 5.x).

**Arduino IDE Board/Tools settings** (carried over from the X1 board bring-up example; the sketch itself does not specify them):
| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Upload Speed | 115200 |
| USB Mode | Hardware CDC and JTAG |
| USB CDC On Boot | Enabled |
| USB Firmware MSC On Boot | Disabled |
| USB DFU On Boot | Disabled |
| Upload Mode | UART0 / Hardware CDC |
| CPU Frequency | 240MHz (WiFi) |
| Flash Mode | QIO 80MHz |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | Huge APP (3MB No OTA/1MB SPIFFS) |
| Core Debug Level | None |
| PSRAM | QSPI PSRAM |
| Arduino Runs On | Core 1 |
| Events Run On | Core 1 |
| Erase All Flash Before Sketch Upload | Disabled |
| JTAG Adapter | Disabled |

## Key configuration
| Setting | Default | Meaning |
|---|---|---|
| `WIFI_SSID` / `WIFI_PASSWORD` | placeholders | Wi-Fi credentials. **Replace them before uploading.** |
| `NTP_SERVER` | `pool.ntp.org` | NTP server |
| `NTP_GMT_OFFSET` | `5 * 3600 + 30 * 60` | Time zone offset (UTC+5:30) |
| `NTP_RESYNC_INTERVAL_MS` | 30 min | Time resync interval |
| `BOOT_WIFI_TIMEOUT_MS` / `BOOT_NTP_TIMEOUT_MS` | 45 s / 30 s | How long `setup()` waits for Wi-Fi and NTP |
| `Q16_ADDR` | `0x23` | X-Q16 I2C address |
| `SLOT_PERIOD_MS` / `SLOTS_PER_CYCLE` | 10 ms / 6 | I2C scheduler slot length and slots per cycle |
| `TEST_SLOW_MODE` | 0 | 1 = 2 s slots, 400 ms between tasks, task order printed |
| `RANDOM_ACTIVITY_MS` | 1000 | Interval of the random Q16/R8 bit toggling (`randomEnabled` is a `const bool`) |
| `LOG_QUEUE_SIZE` / `LOG_DEDUPE_MS` | 48 / 10 s | Log queue depth and duplicate-error suppression window |
| `SD_RETRY_MS` | 10 s | SD re-mount retry interval |
| `ESP32_RESTART_INTERVAL_MS` | 3 h | Automatic restart interval (call disabled in `loop()`) |
| `RTD_TYPE_PT100` | 0 | Sensor type byte sent to the X-RTD4 |

## Full Sketch
```cpp
/*
  ============================================================
  NORVI X EXPANSION MODULES - ARDUINO ESP32 (ESP32-S3)
  ============================================================

  I2C:
    SDA = GPIO8, SCL = GPIO9, 100 kHz

  Modules:
    X-Q16   PCA9555  16 outputs   (Q16_ADDR, see note below)
    X-DI16  PCA9555  16 inputs    0x27
    X-AI4   ADS1115  4 channels   0x48
    X-R8    PCA9538  8 relays     0x73
    X-RTD4  CH1 only              0x3F

  TIME SOURCE:
    Wi-Fi + NTP (configTime / getLocalTime). Resync every 30 minutes.
    DS3231 is NOT used for timestamps. The RTC hardware is ignored.
    Timestamp format: dd/mm/yy hh:mm:ss

  BOOT SEQUENCE:
    setup() now blocks until Wi-Fi is connected and NTP has synced
    (up to 45 s Wi-Fi + 30 s NTP) BEFORE the SD card is initialized.
    This guarantees that /error_log.csv is created with a correct
    date and that every log line gets a real timestamp.

  NOTE ON Q16 ADDRESS:
    Q16_ADDR below is 0x23. Change it if your hardware differs.

  ------------------------------------------------------------
  TASK SCHEDULE (fixed 10 ms slots, absolute time base)
  ------------------------------------------------------------
    RTD4 -> G -> G -> G -> G -> G -> RTD4 -> G -> G -> G -> G -> G -> ...
    where G (group slot) = DI16 -> AI4 -> Q16 -> R8

  ------------------------------------------------------------
  TEST MODE (TEST_SLOW_MODE in the configuration section)
  ------------------------------------------------------------
    1 = 2 s per slot, 400 ms between tasks of a group slot.
    0 = normal 10 ms operation (default).

  ------------------------------------------------------------
  TASK LAYOUT
  ------------------------------------------------------------
    Core 0, priority 5 : i2cSchedulerTask  (ALL I2C traffic)
    Core 1, loop()     : Wi-Fi/NTP, display, serial, SD logging,
                         random activity, 3-hour restart.

  ------------------------------------------------------------
  OTHER FEATURES
  ------------------------------------------------------------
    - Random "code is running" activity every RANDOM_ACTIVITY_MS.
    - SD error log /error_log.csv is append-only, never deleted.
    - Timestamps: NTP time when synced, otherwise UPTIME+Ns.
    - ESP32 software restart every 3 hours.

  Serial (115200):
    R8=0F        set R8 outputs (hex)
    Q16=00FF     set Q16 outputs (hex)
    STATUS       full status report
  ============================================================
*/

#include <Arduino.h>
#include <Wire.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>
#include <sys/time.h>
#include <esp_system.h>
#include <esp_random.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ============================================================
// WI-FI / NTP CONFIGURATION
// ============================================================
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

#define NTP_SERVER      "pool.ntp.org"
#define NTP_GMT_OFFSET  (5 * 3600 + 30 * 60)   // UTC+5:30
#define NTP_DST_OFFSET  0

#define NTP_RESYNC_INTERVAL_MS  (30UL * 60UL * 1000UL)
#define WIFI_RETRY_INTERVAL_MS  (10UL * 1000UL)

// Boot-time blocking timeouts (ms)
#define BOOT_WIFI_TIMEOUT_MS    45000UL
#define BOOT_NTP_TIMEOUT_MS     30000UL

// ============================================================
// LOVYANGFX - NORVI X ST7789 DISPLAY
// ============================================================

class LGFX : public lgfx::LGFX_Device
{
  lgfx::Bus_SPI _bus_instance;
  lgfx::Panel_ST7789 _panel_instance;

public:
  LGFX(void)
  {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 27000000;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = 12;
      cfg.pin_mosi = 11;
      cfg.pin_miso = 13;
      cfg.pin_dc = 46;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs = 45;
      cfg.pin_rst = 47;
      cfg.pin_busy = -1;
      cfg.memory_width = 240;
      cfg.memory_height = 320;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = true;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = true;
      _panel_instance.config(cfg);
    }
    setPanel(&_panel_instance);
  }
};

LGFX tft;

// ============================================================
// CONFIGURATION
// ============================================================

#define I2C_SDA_PIN          8
#define I2C_SCL_PIN          9
#define I2C_FREQUENCY        100000

#define Q16_ADDR             0x23
#define DI16_ADDR            0x27
#define AI4_ADDR             0x48
#define R8_ADDR              0x73
#define RTD_ADDR             0x3F

#define R8_RESET_PIN         21

#define SD_CS_PIN            42
#define TFT_CS_PIN           45

#define ERROR_LOG_FILE       "/error_log.csv"

#define TEST_SLOW_MODE       0
#define TEST_SLOT_MS         2000
#define TEST_SUBSTEP_MS      400

#if TEST_SLOW_MODE
  #define SLOT_PERIOD_MS     TEST_SLOT_MS
#else
  #define SLOT_PERIOD_MS     10
#endif
#define SLOT_PERIOD_US       (SLOT_PERIOD_MS * 1000UL)
#define SLOTS_PER_CYCLE      6
#define SCHEDULER_PRIORITY   5
#define SCHEDULER_CORE       0
#define SCHEDULER_STACK      8192

#define MODULE_RETRY_MS      1000
#define DISPLAY_UPDATE_MS    50
#define STATUS_PRINT_MS      1000
#define RTD_TYPE_PT100       0
#define RTD_STARTUP_DELAY_MS 500

#define RANDOM_ACTIVITY_MS   1000

#define LOG_QUEUE_SIZE       48
#define LOG_MSG_LEN          96
#define LOG_FLUSH_BATCH      8
#define LOG_DEDUPE_MS        10000UL
#define LOG_DEDUPE_SLOTS     16
#define SD_RETRY_MS          10000UL

#define ESP32_RESTART_INTERVAL_MS  (3UL * 60UL * 60UL * 1000UL)

// ============================================================
// REGISTER MAPS
// ============================================================

#define PCA9555_INPUT0       0x00
#define PCA9555_INPUT1       0x01
#define PCA9555_OUTPUT0      0x02
#define PCA9555_OUTPUT1      0x03
#define PCA9555_POLARITY0    0x04
#define PCA9555_POLARITY1    0x05
#define PCA9555_CONFIG0      0x06
#define PCA9555_CONFIG1      0x07

#define PCA9538_INPUT        0x00
#define PCA9538_OUTPUT       0x01
#define PCA9538_POLARITY     0x02
#define PCA9538_CONFIG       0x03

#define ADS_REG_CONVERSION   0x00
#define ADS_REG_CONFIG       0x01

// ============================================================
// GLOBAL STATE
// ============================================================

struct LogEntry
{
  uint32_t ms;
  bool isError;
  char msg[LOG_MSG_LEN];
};

SPIClass sdSPI(FSPI);

bool displayReady = false;
bool sdReady = false;

uint32_t lastDisplayUpdateMs = 0;
uint32_t lastStatusTimeMs = 0;
uint32_t lastSdRetryMs = 0;
uint32_t esp32BootTimeMs = 0;
uint32_t bootCount = 0;

volatile uint32_t errorLogCount = 0;
volatile uint32_t sdWriteFailCount = 0;

// ---- NTP / Wi-Fi state ----
bool     ntpSynced = false;
uint32_t lastNtpSyncMs = 0;
uint32_t lastWifiRetryMs = 0;
uint32_t ntpSyncCount = 0;

// ---- R8 ----
volatile uint8_t r8Command = 0x00;
volatile uint8_t r8LastWritten = 0xFF;
volatile uint8_t r8PinReadback = 0;
volatile bool r8Initialized = false;
volatile bool r8WriteValid = false;
volatile bool r8ReadbackValid = false;
volatile bool r8VerifyOK = false;
volatile uint32_t r8WriteCount = 0;
volatile uint32_t r8WriteErrorCount = 0;
volatile uint32_t r8VerifyErrorCount = 0;
uint32_t r8LastInitAttemptMs = 0;

// ---- Q16 ----
volatile uint16_t q16Command = 0x0000;
volatile uint16_t q16LastWritten = 0xFFFF;
volatile uint16_t q16PinReadback = 0x0000;
volatile bool q16Initialized = false;
volatile bool q16WriteValid = false;
volatile bool q16ReadbackValid = false;
volatile bool q16VerifyOK = false;
volatile uint32_t q16WriteCount = 0;
volatile uint32_t q16WriteErrorCount = 0;
volatile uint32_t q16VerifyErrorCount = 0;
volatile uint32_t q16InitErrorCount = 0;
uint32_t q16LastInitAttemptMs = 0;

// ---- DI16 ----
volatile uint16_t di16Inputs = 0;
volatile bool di16Valid = false;
volatile bool di16Initialized = false;
volatile uint16_t di16LastChangeMask = 0;
volatile uint32_t di16ChangeCount = 0;
volatile uint32_t di16ReadCount = 0;
volatile uint32_t di16ErrorCount = 0;
uint32_t di16LastInitAttemptMs = 0;

// ---- AI4 ----
volatile int16_t ai4Raw[4] = {0, 0, 0, 0};
volatile int16_t ai4Min[4] = {32767, 32767, 32767, 32767};
volatile int16_t ai4Max[4] = {-32768, -32768, -32768, -32768};
volatile bool ai4Valid[4] = {false, false, false, false};
volatile uint32_t ai4ReadCount[4] = {0, 0, 0, 0};
volatile uint16_t ai4ConfigRegister = 0;
volatile uint32_t ai4ErrorCount = 0;
bool ai4ConvPending = false;
uint8_t ai4PendingChannel = 0;
uint8_t ai4NextChannel = 0;

// ---- RTD4 CH1 ----
struct RTDRecord
{
  uint8_t channel;
  float temperature;
  float resistance;
  uint8_t fault;
  bool valid;
};

RTDRecord rtdCH1 = {1, 0.0f, 0.0f, 0, false};
portMUX_TYPE rtdMux = portMUX_INITIALIZER_UNLOCKED;

bool rtdRequestPending = false;
volatile uint32_t rtdCRCErrorCount = 0;
volatile uint32_t rtdRXErrorCount = 0;
volatile uint32_t rtdReadCount = 0;

volatile uint32_t i2cErrorCount = 0;

volatile uint32_t slotCountTotal = 0;
volatile uint32_t rtdSlotCount = 0;
volatile uint32_t groupSlotCount = 0;
volatile uint32_t slotOverrunCount = 0;
volatile uint32_t slotExecLastUs = 0;
volatile uint32_t rtdExecMaxUs = 0;
volatile uint32_t groupExecMaxUs = 0;
volatile uint32_t slotIntervalMinUs = UINT32_MAX;
volatile uint32_t slotIntervalMaxUs = 0;

#define TASK_NONE   0
#define TASK_RTD4   1
#define TASK_DI16   2
#define TASK_AI4    3
#define TASK_Q16    4
#define TASK_R8     5

static const char *const taskNames[6] = {"-", "RTD4", "DI16", "AI4", "Q16", "R8"};

volatile uint8_t currentTask = TASK_NONE;
volatile uint8_t currentSlotIdx = 0;
volatile uint32_t taskEventCount = 0;

const bool randomEnabled = true;
uint32_t lastRandomMs = 0;
uint8_t lastRandomQ16Bit = 0;
uint8_t lastRandomR8Bit = 0;
uint32_t randomEventCount = 0;

char serialBuffer[32];
uint8_t serialBufferIndex = 0;
bool statusRequested = false;

static bool getNtpEpoch(uint32_t &epoch)
{
  struct timeval tv;
  if (gettimeofday(&tv, nullptr) != 0) return false;
  if (tv.tv_sec < 1000000000L) return false;
  epoch = (uint32_t)tv.tv_sec;
  return true;
}

static void epochToString(uint32_t epoch, char *buf, size_t size)
{
  uint32_t secs = epoch % 86400UL;
  int z = (int)(epoch / 86400UL) + 719468;

  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = (int)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  unsigned d = doy - (153 * mp + 2) / 5 + 1;
  unsigned m = (mp < 10) ? (mp + 3) : (mp - 9);

  if (m <= 2) y++;

  snprintf(buf, size, "%02u/%02u/%02d %02u:%02u:%02u",
           d, m, y % 100,
           (unsigned)(secs / 3600),
           (unsigned)((secs % 3600) / 60),
           (unsigned)(secs % 60));
}

void makeTimestamp(uint32_t eventMs, char *buf, size_t size)
{
  uint32_t nowEpoch;
  if (ntpSynced && getNtpEpoch(nowEpoch))
  {
    uint32_t nowMs = millis();
    int32_t deltaMs = (int32_t)(eventMs - nowMs);
    if (deltaMs > 0) deltaMs = 0;

    uint32_t eventEpoch = nowEpoch - (uint32_t)((-deltaMs) / 1000L);

    // CSV timestamp correction: source timestamp is 5 h 30 min behind local time.
    eventEpoch += (5UL * 3600UL) + (30UL * 60UL);

    epochToString(eventEpoch, buf, size);
  }
  else
  {
    snprintf(buf, size, "UPTIME+%lus", (unsigned long)(eventMs / 1000UL));
  }
}

static void startWifi()
{
  Serial.printf("[WiFi] Connecting to %s ...\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiRetryMs = millis();
}

// Blocking sync: returns true if the system clock was set.
static bool syncNtpBlocking(uint32_t timeoutMs)
{
  Serial.println("[NTP] Requesting time from server...");
  configTime(NTP_GMT_OFFSET, NTP_DST_OFFSET, NTP_SERVER);

  uint32_t start = millis();
  struct tm timeinfo;

  while ((millis() - start) < timeoutMs)
  {
    if (getLocalTime(&timeinfo, 200))
    {
      ntpSynced = true;
      lastNtpSyncMs = millis();
      ntpSyncCount++;

      char stamp[24];
      epochToString((uint32_t)time(nullptr), stamp, sizeof(stamp));
      Serial.printf("[NTP] Synced: %s (count=%lu)\n", stamp, (unsigned long)ntpSyncCount);
      return true;
    }
    delay(200);
  }

  Serial.println("[NTP] Sync failed (timeout)");
  return false;
}

void serviceNtp()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    ntpSynced = false;
    if ((millis() - lastWifiRetryMs) >= WIFI_RETRY_INTERVAL_MS)
    {
      lastWifiRetryMs = millis();
      Serial.println("[WiFi] Reconnecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  bool needSync = false;
  if (!ntpSynced) needSync = true;
  else if ((millis() - lastNtpSyncMs) >= NTP_RESYNC_INTERVAL_MS) needSync = true;

  if (needSync) syncNtpBlocking(5000);  // short resync in loop
}

struct DedupeEntry
{
  bool used;
  uint32_t hash;
  uint32_t ms;
};

static LogEntry logQueue[LOG_QUEUE_SIZE];
static volatile uint16_t logHead = 0;
static volatile uint16_t logTail = 0;
static volatile uint32_t logDropped = 0;
static volatile uint32_t logSuppressed = 0;
static DedupeEntry dedupeTable[LOG_DEDUPE_SLOTS];
static portMUX_TYPE logMux = portMUX_INITIALIZER_UNLOCKED;

static uint32_t fnv1a(const char *s)
{
  uint32_t h = 2166136261UL;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619UL; }
  return h;
}

static void enqueueLog(bool isError, const char *message)
{
  if (message == nullptr || message[0] == '\0') return;

  uint32_t now = millis();
  uint32_t hash = fnv1a(message);

  portENTER_CRITICAL(&logMux);

  if (isError)
  {
    int match = -1, freeSlot = -1, oldest = 0;
    uint32_t oldestAge = 0;

    for (int i = 0; i < LOG_DEDUPE_SLOTS; i++)
    {
      if (!dedupeTable[i].used) { if (freeSlot < 0) freeSlot = i; continue; }
      if (dedupeTable[i].hash == hash) { match = i; break; }
      uint32_t age = now - dedupeTable[i].ms;
      if (age >= oldestAge) { oldestAge = age; oldest = i; }
    }

    if (match >= 0)
    {
      if ((now - dedupeTable[match].ms) < LOG_DEDUPE_MS)
      {
        logSuppressed++;
        portEXIT_CRITICAL(&logMux);
        return;
      }
      dedupeTable[match].ms = now;
    }
    else
    {
      int slot = (freeSlot >= 0) ? freeSlot : oldest;
      dedupeTable[slot].used = true;
      dedupeTable[slot].hash = hash;
      dedupeTable[slot].ms = now;
    }
  }

  uint16_t next = (logHead + 1) % LOG_QUEUE_SIZE;
  if (next == logTail) { logDropped++; }
  else
  {
    logQueue[logHead].ms = now;
    logQueue[logHead].isError = isError;
    strncpy(logQueue[logHead].msg, message, LOG_MSG_LEN - 1);
    logQueue[logHead].msg[LOG_MSG_LEN - 1] = '\0';
    logHead = next;
  }

  portEXIT_CRITICAL(&logMux);
}

void logError(const char *message) { enqueueLog(true, message); }
void logInfo(const char *message)  { enqueueLog(false, message); }

static bool popLog(LogEntry &out)
{
  bool ok = false;
  portENTER_CRITICAL(&logMux);
  if (logTail != logHead)
  {
    out = logQueue[logTail];
    logTail = (logTail + 1) % LOG_QUEUE_SIZE;
    ok = true;
  }
  portEXIT_CRITICAL(&logMux);
  return ok;
}

bool mountSD()
{
  pinMode(TFT_CS_PIN, OUTPUT);
  digitalWrite(TFT_CS_PIN, HIGH);
  pinMode(SD_CS_PIN, OUTPUT);
  digitalWrite(SD_CS_PIN, HIGH);
  sdSPI.begin(12, 13, 11, SD_CS_PIN);

  if (!SD.begin(SD_CS_PIN, sdSPI, 10000000))
  {
    sdReady = false;
    return false;
  }

  sdReady = true;

  if (!SD.exists(ERROR_LOG_FILE))
  {
    File logFile = SD.open(ERROR_LOG_FILE, FILE_WRITE);
    if (logFile) { logFile.println("timestamp,type,message"); logFile.close(); }
    else { Serial.println("[SD ERROR] Could not create error_log.csv"); }
  }
  return true;
}

void initSDCard()
{
  Serial.println("[SD] Initializing SD card...");
  if (mountSD())
  {
    Serial.printf("[SD] Card initialized. Size: %llu MB\n",
                  SD.cardSize() / (1024ULL * 1024ULL));
    Serial.println("[SD] Existing error log is kept (append mode).");
  }
  else
  {
    Serial.println("[SD ERROR] SD initialization failed. Logging to Serial only.");
  }
}

void flushLog()
{
  static LogEntry entry;
  File logFile;
  bool opened = false;
  uint8_t processed = 0;

  while (processed < LOG_FLUSH_BATCH && popLog(entry))
  {
    processed++;

    char timestamp[24];
    makeTimestamp(entry.ms, timestamp, sizeof(timestamp));

    Serial.printf("[%s] %s | %s\n",
                  entry.isError ? "ERROR" : "INFO",
                  timestamp,
                  entry.msg);

    if (!sdReady) continue;

    if (!opened)
    {
      logFile = SD.open(ERROR_LOG_FILE, FILE_APPEND);
      opened = (bool)logFile;
      if (!opened)
      {
        sdWriteFailCount++;
        sdReady = false;
        lastSdRetryMs = millis();
        Serial.println("[SD ERROR] Could not open error_log.csv (will retry mount)");
        continue;
      }
    }

    char escaped[LOG_MSG_LEN * 2 + 1];
    size_t o = 0;
    for (const char *p = entry.msg; *p != '\0' && o < sizeof(escaped) - 2; p++)
    {
      if (*p == '"') escaped[o++] = '"';
      escaped[o++] = *p;
    }
    escaped[o] = '\0';

    char line[LOG_MSG_LEN * 2 + 64];
    snprintf(line, sizeof(line), "%s,%s,\"%s\"",
             timestamp,
             entry.isError ? "ERROR" : "INFO",
             escaped);

    logFile.println(line);

    if (logFile.getWriteError())
    {
      sdWriteFailCount++;
      Serial.println("[SD ERROR] Failed writing error_log.csv");
    }
    else if (entry.isError) errorLogCount++;
  }

  if (opened) logFile.close();
}

void sdRetryIfNeeded()
{
  if (sdReady) return;
  if ((millis() - lastSdRetryMs) < SD_RETRY_MS) return;
  lastSdRetryMs = millis();
  SD.end();
  if (mountSD())
  {
    Serial.println("[SD] Card re-mounted.");
    logInfo("SD card re-mounted");
  }
}

bool i2cWrite(uint8_t address, const uint8_t *data, size_t length)
{
  Wire.beginTransmission(address);
  for (size_t i = 0; i < length; i++) Wire.write(data[i]);
  if (Wire.endTransmission() != 0) { i2cErrorCount++; return false; }
  return true;
}

bool i2cRead(uint8_t address, uint8_t *data, size_t length)
{
  uint8_t received = Wire.requestFrom(address, (uint8_t)length);
  if (received != length)
  {
    while (Wire.available()) Wire.read();
    i2cErrorCount++;
    return false;
  }
  for (size_t i = 0; i < length; i++)
  {
    if (!Wire.available())
    {
      i2cErrorCount++;
      while (Wire.available()) Wire.read();
      return false;
    }
    data[i] = Wire.read();
  }
  return true;
}

bool readRegister(uint8_t address, uint8_t reg, uint8_t &value)
{
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) { i2cErrorCount++; return false; }
  if (Wire.requestFrom(address, (uint8_t)1) != 1 || !Wire.available())
  { i2cErrorCount++; return false; }
  value = Wire.read();
  return true;
}

bool readRegister16LE(uint8_t address, uint8_t reg, uint16_t &value)
{
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) { i2cErrorCount++; return false; }
  if (Wire.requestFrom(address, (uint8_t)2) != 2 || Wire.available() < 2)
  { i2cErrorCount++; return false; }
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  value = (uint16_t)lo | ((uint16_t)hi << 8);
  return true;
}

bool readADS1115Register16(uint8_t reg, uint16_t &value)
{
  Wire.beginTransmission(AI4_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) { i2cErrorCount++; return false; }
  if (Wire.requestFrom(AI4_ADDR, (uint8_t)2) != 2 || Wire.available() < 2)
  { i2cErrorCount++; return false; }
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();
  value = ((uint16_t)hi << 8) | lo;
  return true;
}

bool writeRegister(uint8_t address, uint8_t reg, uint8_t value)
{
  uint8_t tx[2] = {reg, value};
  return i2cWrite(address, tx, sizeof(tx));
}

bool i2cDevicePresent(uint8_t address)
{
  Wire.beginTransmission(address);
  if (Wire.endTransmission() != 0) { i2cErrorCount++; return false; }
  return true;
}

bool initR8()
{
  bool ok = true;
  uint8_t initial = r8Command;
  r8LastInitAttemptMs = millis();
  if (!writeRegister(R8_ADDR, PCA9538_OUTPUT, initial)) ok = false;
  if (!writeRegister(R8_ADDR, PCA9538_POLARITY, 0x00)) ok = false;
  if (!writeRegister(R8_ADDR, PCA9538_CONFIG, 0x00)) ok = false;
  r8Initialized = ok;
  if (ok) { r8LastWritten = initial; r8WriteValid = true; }
  else { r8WriteValid = false; logError("X-R8 initialization failed"); }
  return ok;
}

bool initQ16()
{
  bool ok = true;
  uint16_t initialState = q16Command;
  q16LastInitAttemptMs = millis();
  if (!writeRegister(Q16_ADDR, PCA9555_OUTPUT0, (uint8_t)(initialState & 0xFF))) ok = false;
  if (!writeRegister(Q16_ADDR, PCA9555_OUTPUT1, (uint8_t)(initialState >> 8))) ok = false;
  if (!writeRegister(Q16_ADDR, PCA9555_POLARITY0, 0x00)) ok = false;
  if (!writeRegister(Q16_ADDR, PCA9555_POLARITY1, 0x00)) ok = false;
  if (!writeRegister(Q16_ADDR, PCA9555_CONFIG0, 0x00)) ok = false;
  if (!writeRegister(Q16_ADDR, PCA9555_CONFIG1, 0x00)) ok = false;
  q16Initialized = ok;
  if (ok) { q16LastWritten = initialState; q16WriteValid = true; q16ReadbackValid = false; }
  else { q16InitErrorCount++; q16WriteValid = false; logError("X-Q16 initialization failed"); }
  return ok;
}

bool initDI16()
{
  bool ok = true;
  di16LastInitAttemptMs = millis();
  if (!writeRegister(DI16_ADDR, PCA9555_CONFIG0, 0xFF)) ok = false;
  if (!writeRegister(DI16_ADDR, PCA9555_CONFIG1, 0xFF)) ok = false;
  di16Initialized = ok;
  if (!ok) logError("X-DI16 initialization failed");
  return ok;
}

bool initAI4()
{
  bool ok = i2cDevicePresent(AI4_ADDR);
  if (!ok) logError("X-AI4 device not responding");
  return ok;
}

bool initRTD4()
{
  bool ok = i2cDevicePresent(RTD_ADDR);
  if (!ok) logError("X-RTD4 device not responding");
  return ok;
}

void q16Service()
{
  if (!q16Initialized)
  {
    if ((millis() - q16LastInitAttemptMs) >= MODULE_RETRY_MS) initQ16();
    return;
  }
  uint16_t command = q16Command;
  if (!(command == q16LastWritten && q16WriteValid))
  {
    bool okLow = writeRegister(Q16_ADDR, PCA9555_OUTPUT0, (uint8_t)(command & 0xFF));
    bool okHigh = writeRegister(Q16_ADDR, PCA9555_OUTPUT1, (uint8_t)(command >> 8));
    if (okLow && okHigh) { q16LastWritten = command; q16WriteValid = true; q16WriteCount++; }
    else { q16WriteValid = false; q16WriteErrorCount++; logError("X-Q16 output write failed"); return; }
  }
  uint16_t value = 0;
  if (readRegister16LE(Q16_ADDR, PCA9555_INPUT0, value))
  {
    q16PinReadback = value;
    q16ReadbackValid = true;
    q16VerifyOK = (value == q16LastWritten);
    if (!q16VerifyOK) { q16VerifyErrorCount++; logError("X-Q16 output readback mismatch"); }
  }
  else
  {
    q16ReadbackValid = false; q16VerifyOK = false; q16VerifyErrorCount++;
    logError("X-Q16 output readback failed");
  }
}

void r8Service()
{
  if (!r8Initialized)
  {
    if ((millis() - r8LastInitAttemptMs) >= MODULE_RETRY_MS) initR8();
    return;
  }
  uint8_t command = r8Command;
  if (!(command == r8LastWritten && r8WriteValid))
  {
    if (writeRegister(R8_ADDR, PCA9538_OUTPUT, command))
    { r8LastWritten = command; r8WriteValid = true; r8WriteCount++; }
    else { r8WriteValid = false; r8WriteErrorCount++; logError("X-R8 output write failed"); return; }
  }
  uint8_t inputState = 0;
  if (!readRegister(R8_ADDR, PCA9538_INPUT, inputState))
  {
    r8ReadbackValid = false; r8VerifyOK = false; r8VerifyErrorCount++;
    logError("X-R8 output readback failed");
    return;
  }
  r8PinReadback = inputState;
  r8ReadbackValid = true;
  r8VerifyOK = (inputState == r8LastWritten);
  if (!r8VerifyOK) { r8VerifyErrorCount++; logError("X-R8 output readback mismatch"); }
}

void di16Service()
{
  if (!di16Initialized)
  {
    if ((millis() - di16LastInitAttemptMs) >= MODULE_RETRY_MS) initDI16();
    di16Valid = false;
    return;
  }
  uint16_t value = 0;
  if (readRegister16LE(DI16_ADDR, PCA9555_INPUT0, value))
  {
    if (di16Valid && value != di16Inputs)
    {
      di16LastChangeMask = (uint16_t)(value ^ di16Inputs);
      di16ChangeCount++;
    }
    di16Inputs = value;
    di16Valid = true;
    di16ReadCount++;
  }
  else { di16Valid = false; di16ErrorCount++; logError("X-DI16 input read failed"); }
}

static void ai4Fail(uint8_t channel, const char *what)
{
  char text[56];
  ai4Valid[channel] = false;
  ai4ErrorCount++;
  snprintf(text, sizeof(text), "X-AI4 CH%u %s", channel + 1, what);
  logError(text);
}

static bool ai4StartConversion(uint8_t channel)
{
  uint16_t mux = 0x04 + channel;
  uint16_t config = 0x8000 | (mux << 12) | (0x02 << 9) | (0x01 << 8) | (0x07 << 5) | 0x0003;
  uint8_t tx[3] = { ADS_REG_CONFIG, (uint8_t)(config >> 8), (uint8_t)(config & 0xFF) };
  return i2cWrite(AI4_ADDR, tx, sizeof(tx));
}

void ai4Service()
{
  if (ai4ConvPending)
  {
    uint8_t ch = ai4PendingChannel;
    uint16_t cfg = 0;
    ai4ConvPending = false;
    if (!readADS1115Register16(ADS_REG_CONFIG, cfg)) { ai4Fail(ch, "conversion status read failed"); }
    else
    {
      ai4ConfigRegister = cfg;
      if (!(cfg & 0x8000)) { ai4Fail(ch, "conversion not ready"); }
      else
      {
        uint16_t conversion = 0;
        if (readADS1115Register16(ADS_REG_CONVERSION, conversion))
        {
          int16_t raw = (int16_t)conversion;
          ai4Raw[ch] = raw; ai4Valid[ch] = true; ai4ReadCount[ch]++;
          if (raw < ai4Min[ch]) ai4Min[ch] = raw;
          if (raw > ai4Max[ch]) ai4Max[ch] = raw;
        }
        else { ai4Fail(ch, "conversion data read failed"); }
      }
    }
  }
  uint8_t next = ai4NextChannel;
  ai4NextChannel = (next + 1) & 0x03;
  if (ai4StartConversion(next)) { ai4ConvPending = true; ai4PendingChannel = next; }
  else { ai4Fail(next, "conversion start failed"); }
}

uint8_t crc8RTD(const uint8_t *data, uint8_t length)
{
  uint8_t crc = 0x00;
  while (length--)
  {
    uint8_t extract = *data++;
    for (uint8_t i = 0; i < 8; i++)
    {
      uint8_t sum = (crc ^ extract) & 0x01;
      crc >>= 1;
      if (sum) crc ^= 0x8C;
      extract >>= 1;
    }
  }
  return crc;
}

static void rtdSetInvalid()
{
  portENTER_CRITICAL(&rtdMux);
  rtdCH1.valid = false;
  portEXIT_CRITICAL(&rtdMux);
}

static bool rtdDecodeChannel1(const uint8_t *buffer)
{
  if (crc8RTD(buffer, 11) != buffer[11])
  { rtdCRCErrorCount++; rtdSetInvalid(); logError("X-RTD4 CH1 CRC validation failed"); return false; }
  float temperature = 0.0f;
  float resistance = 0.0f;
  memcpy(&temperature, &buffer[2], sizeof(float));
  memcpy(&resistance, &buffer[6], sizeof(float));
  portENTER_CRITICAL(&rtdMux);
  rtdCH1.channel = 1; rtdCH1.temperature = temperature; rtdCH1.resistance = resistance;
  rtdCH1.fault = buffer[10]; rtdCH1.valid = true;
  portEXIT_CRITICAL(&rtdMux);
  rtdReadCount++;
  if (buffer[10] != 0) logError("X-RTD4 CH1 sensor reports a hardware fault");
  return true;
}

static void rtdReadResponse()
{
  uint8_t response[24];
  if (!i2cRead(RTD_ADDR, response, sizeof(response)))
  { rtdRXErrorCount++; rtdSetInvalid(); logError("X-RTD4 CH1 response reception failed"); return; }
  for (uint8_t record = 0; record < 2; record++)
  {
    const uint8_t *recordData = &response[record * 12];
    if (recordData[1] == 1) { rtdDecodeChannel1(recordData); return; }
  }
  rtdSetInvalid(); rtdRXErrorCount++; logError("X-RTD4 response did not contain CH1");
}

static void rtdSendRequest()
{
  const uint8_t request[4] = { 0x01, RTD_TYPE_PT100, 0x01, 0x02 };
  if (i2cWrite(RTD_ADDR, request, sizeof(request))) { rtdRequestPending = true; }
  else { rtdRequestPending = false; rtdRXErrorCount++; logError("X-RTD4 CH1 request transmission failed"); }
}

static void enterTask(uint8_t task)
{
  currentTask = task;
  taskEventCount++;
#if TEST_SLOW_MODE
  vTaskDelay(pdMS_TO_TICKS(TEST_SUBSTEP_MS));
#endif
}

void slotRTD()
{
  enterTask(TASK_RTD4);
  if (rtdRequestPending) { rtdRequestPending = false; rtdReadResponse(); }
  rtdSendRequest();
}

void slotGroup()
{
  enterTask(TASK_DI16); di16Service();
  enterTask(TASK_AI4);  ai4Service();
  enterTask(TASK_Q16);  q16Service();
  enterTask(TASK_R8);   r8Service();
}

void announceTaskOrder()
{
#if TEST_SLOW_MODE
  static uint32_t shown = 0;
  uint32_t n = taskEventCount;
  if (n != shown)
  {
    shown = n;
    uint8_t slot = currentSlotIdx;
    uint8_t task = currentTask;
    Serial.printf("[TEST] slot %u/%u (%s) -> task %s\n",
                  slot + 1, SLOTS_PER_CYCLE,
                  slot == 0 ? "RTD4" : "GROUP",
                  taskNames[task < 6 ? task : 0]);
  }
#endif
}

void i2cSchedulerTask(void *parameter)
{
  (void)parameter;
  TickType_t lastWake = xTaskGetTickCount();
  uint8_t slot = 0;
  int64_t previousStartUs = 0;

  for (;;)
  {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SLOT_PERIOD_MS));
    int64_t startUs = esp_timer_get_time();
    if (previousStartUs != 0)
    {
      uint32_t interval = (uint32_t)(startUs - previousStartUs);
      if (interval < slotIntervalMinUs) slotIntervalMinUs = interval;
      if (interval > slotIntervalMaxUs) slotIntervalMaxUs = interval;
    }
    previousStartUs = startUs;

    bool isRtdSlot = (slot == 0);
    currentSlotIdx = slot;

    if (isRtdSlot) slotRTD();
    else slotGroup();

    uint32_t execUs = (uint32_t)(esp_timer_get_time() - startUs);
    slotExecLastUs = execUs;
    slotCountTotal++;

    if (isRtdSlot)
    {
      rtdSlotCount++;
      if (execUs > rtdExecMaxUs) rtdExecMaxUs = execUs;
    }
    else
    {
      groupSlotCount++;
      if (execUs > groupExecMaxUs) groupExecMaxUs = execUs;
    }

    if (execUs >= SLOT_PERIOD_US) { slotOverrunCount++; logError("I2C slot execution exceeded 10 ms"); }

    slot++;
    if (slot >= SLOTS_PER_CYCLE) slot = 0;
  }
}

void randomActivity()
{
  if (!randomEnabled) return;
  if ((millis() - lastRandomMs) < RANDOM_ACTIVITY_MS) return;
  lastRandomMs = millis();
  uint8_t qBit = (uint8_t)(esp_random() % 16);
  uint8_t rBit = (uint8_t)(esp_random() % 8);
  q16Command = (uint16_t)(q16Command ^ (1u << qBit));
  r8Command = (uint8_t)(r8Command ^ (1u << rBit));
  lastRandomQ16Bit = qBit;
  lastRandomR8Bit = rBit;
  randomEventCount++;
}

void announceOutputWrites()
{
  static uint32_t shownQ16 = 0;
  static uint32_t shownR8 = 0;
  uint32_t q = q16WriteCount;
  if (q != shownQ16)
  {
    shownQ16 = q;
    Serial.printf("[Q16] Output update: 0x%04X (writes=%lu)\n",
                  (unsigned int)q16LastWritten, (unsigned long)q);
  }
  uint32_t r = r8WriteCount;
  if (r != shownR8)
  {
    shownR8 = r;
    Serial.printf("[R8] Output update: 0x%02X (writes=%lu)\n",
                  (unsigned int)r8LastWritten, (unsigned long)r);
  }
}

void executeSerialCommand(char *command)
{
  for (uint8_t i = 0; command[i] != '\0'; i++)
    if (command[i] >= 'a' && command[i] <= 'z') command[i] -= 32;

  if (strncmp(command, "R8=", 3) == 0)
  {
    char *endPointer = nullptr;
    unsigned long value = strtoul(command + 3, &endPointer, 16);
    if (endPointer != command + 3 && *endPointer == '\0')
    {
      r8Command = (uint8_t)(value & 0xFF);
      Serial.printf("R8 command set to 0x%02X\n", (unsigned int)r8Command);
    }
    else { Serial.println("Invalid R8 command"); logError("Invalid serial command for R8"); }
  }
  else if (strncmp(command, "Q16=", 4) == 0)
  {
    char *endPointer = nullptr;
    unsigned long value = strtoul(command + 4, &endPointer, 16);
    if (endPointer != command + 4 && *endPointer == '\0' && value <= 0xFFFFUL)
    {
      q16Command = (uint16_t)value;
      Serial.printf("Q16 command set to 0x%04X\n", (unsigned int)q16Command);
    }
    else { Serial.println("Invalid Q16 command (use Q16=0000 to Q16=FFFF)"); logError("Invalid serial command for Q16"); }
  }
  else if (strcmp(command, "STATUS") == 0) { statusRequested = true; }
}

void processSerialCommands()
{
  while (Serial.available())
  {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n')
    {
      serialBuffer[serialBufferIndex] = '\0';
      if (serialBufferIndex > 0) executeSerialCommand(serialBuffer);
      serialBufferIndex = 0;
    }
    else if (serialBufferIndex < sizeof(serialBuffer) - 1)
      serialBuffer[serialBufferIndex++] = c;
    else
    {
      serialBufferIndex = 0;
      Serial.println("Serial command too long");
      logError("Serial command exceeded buffer length");
    }
  }
}

static RTDRecord getRTD()
{
  RTDRecord copy;
  portENTER_CRITICAL(&rtdMux);
  copy = rtdCH1;
  portEXIT_CRITICAL(&rtdMux);
  return copy;
}

void printSummary()
{
  RTDRecord rtd = getRTD();
  Serial.printf(
    "[t=%lus] Q16 %04X/%04X %s | R8 %02X/%02X %s | DI16 %04X chg=%lu | "
    "AI4 %d %d %d %d | RTD %s%.2fC | I2Cerr=%lu ovr=%lu | WiFi:%s NTP:%s\n",
    (unsigned long)(millis() / 1000UL),
    (unsigned int)q16Command, (unsigned int)q16PinReadback, q16VerifyOK ? "OK" : "--",
    (unsigned int)r8Command, (unsigned int)r8PinReadback, r8VerifyOK ? "OK" : "--",
    (unsigned int)di16Inputs, (unsigned long)di16ChangeCount,
    (int)ai4Raw[0], (int)ai4Raw[1], (int)ai4Raw[2], (int)ai4Raw[3],
    rtd.valid ? "" : "(invalid) ", rtd.temperature,
    (unsigned long)i2cErrorCount, (unsigned long)slotOverrunCount,
    WiFi.status() == WL_CONNECTED ? "UP" : "DOWN",
    ntpSynced ? "OK" : "NO");
}

void printStatus()
{
  RTDRecord rtd = getRTD();
  Serial.println();
  Serial.println("========== NORVI I2C STATUS ==========");

  Serial.printf("X-R8   : init=%s cmd=0x%02X written=0x%02X readback=0x%02X write=%s verify=%s\n",
                r8Initialized ? "OK" : "ERROR",
                (unsigned int)r8Command, (unsigned int)r8LastWritten, (unsigned int)r8PinReadback,
                r8WriteValid ? "OK" : "ERROR",
                !r8ReadbackValid ? "READ ERROR" : (r8VerifyOK ? "PASS" : "MISMATCH"));

  Serial.printf("X-Q16  : addr=0x%02X init=%s cmd=0x%04X written=0x%04X readback=0x%04X write=%s verify=%s\n",
                Q16_ADDR, q16Initialized ? "OK" : "ERROR",
                (unsigned int)q16Command, (unsigned int)q16LastWritten, (unsigned int)q16PinReadback,
                q16WriteValid ? "OK" : "ERROR",
                !q16ReadbackValid ? "READ ERROR" : (q16VerifyOK ? "PASS" : "MISMATCH"));

  Serial.printf("X-DI16 : inputs=0x%04X valid=%s reads=%lu changes=%lu lastChangeMask=0x%04X\n",
                (unsigned int)di16Inputs, di16Valid ? "YES" : "NO",
                (unsigned long)di16ReadCount, (unsigned long)di16ChangeCount,
                (unsigned int)di16LastChangeMask);

  for (uint8_t ch = 0; ch < 4; ch++)
    Serial.printf("X-AI4  : CH%u raw=%d min=%d max=%d reads=%lu [%s]\n",
                  ch + 1, (int)ai4Raw[ch], (int)ai4Min[ch], (int)ai4Max[ch],
                  (unsigned long)ai4ReadCount[ch], ai4Valid[ch] ? "VALID" : "WAIT");

  if (rtd.valid)
    Serial.printf("X-RTD4 : CH1 %.2f C | %.2f Ohm | fault=0x%02X | reads=%lu\n",
                  rtd.temperature, rtd.resistance, (unsigned int)rtd.fault, (unsigned long)rtdReadCount);
  else
    Serial.println("X-RTD4 : CH1 NOT VALID");

  Serial.println();
  Serial.println("SCHEDULER (10 ms slots):");
  Serial.printf("  Slots total/rtd/group : %lu / %lu / %lu\n",
                (unsigned long)slotCountTotal, (unsigned long)rtdSlotCount, (unsigned long)groupSlotCount);
  Serial.printf("  Last slot exec        : %lu us\n", (unsigned long)slotExecLastUs);
  Serial.printf("  Max exec rtd / group  : %lu / %lu us\n",
                (unsigned long)rtdExecMaxUs, (unsigned long)groupExecMaxUs);
  Serial.printf("  Slot interval min/max : %lu / %lu us\n",
                (unsigned long)slotIntervalMinUs, (unsigned long)slotIntervalMaxUs);
  Serial.printf("  Overruns              : %lu\n", (unsigned long)slotOverrunCount);

  Serial.println();
  Serial.println("ERROR COUNTERS:");
  Serial.printf("  I2C errors        : %lu\n", (unsigned long)i2cErrorCount);
  Serial.printf("  R8  write/verify  : %lu / %lu (writes %lu)\n",
                (unsigned long)r8WriteErrorCount, (unsigned long)r8VerifyErrorCount, (unsigned long)r8WriteCount);
  Serial.printf("  Q16 init/wr/vfy   : %lu / %lu / %lu (writes %lu)\n",
                (unsigned long)q16InitErrorCount, (unsigned long)q16WriteErrorCount,
                (unsigned long)q16VerifyErrorCount, (unsigned long)q16WriteCount);
  Serial.printf("  DI16 errors       : %lu\n", (unsigned long)di16ErrorCount);
  Serial.printf("  AI4 errors        : %lu\n", (unsigned long)ai4ErrorCount);
  Serial.printf("  RTD CRC / RX      : %lu / %lu\n",
                (unsigned long)rtdCRCErrorCount, (unsigned long)rtdRXErrorCount);

  Serial.println();
  Serial.printf("  SD card           : %s (write failures %lu)\n",
                sdReady ? "READY" : "NOT READY", (unsigned long)sdWriteFailCount);
  Serial.printf("  Wi-Fi             : %s\n", WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");
  Serial.printf("  NTP synced        : %s (syncs %lu, last %lu s ago)\n",
                ntpSynced ? "YES" : "NO", (unsigned long)ntpSyncCount,
                ntpSynced ? (unsigned long)((millis() - lastNtpSyncMs) / 1000UL) : 0);
  Serial.printf("  Logged errors     : %lu\n", (unsigned long)errorLogCount);
  Serial.printf("  Log suppressed    : %lu (duplicates)\n", (unsigned long)logSuppressed);
  Serial.printf("  Log dropped       : %lu (queue full)\n", (unsigned long)logDropped);
  Serial.printf("  Random activity   : %s (events %lu, last Q16 bit %u, R8 bit %u)\n",
                randomEnabled ? "ON" : "OFF", (unsigned long)randomEventCount, lastRandomQ16Bit, lastRandomR8Bit);

  uint32_t uptimeMs = millis() - esp32BootTimeMs;
  uint32_t remainingMs = (uptimeMs >= ESP32_RESTART_INTERVAL_MS) ? 0 : (ESP32_RESTART_INTERVAL_MS - uptimeMs);
  Serial.printf("  Boot number       : %lu\n", (unsigned long)bootCount);
  Serial.printf("  ESP32 uptime      : %lu min\n", (unsigned long)(uptimeMs / 60000UL));
  Serial.printf("  Restart in        : %lu min\n", (unsigned long)(remainingMs / 60000UL));
  Serial.println("======================================");
  Serial.println();
}

#define COL_BG      0x0841
#define COL_WHITE   0xFFFF
#define COL_CYAN    0x7DFF
#define COL_GREY    0xA514
#define COL_LINE    0x39E7
#define COL_GREEN   0x07E0
#define COL_RED     0xF800

static const char *moduleLabels[5] =
{
  "Q16 OUTPUT", "R8 RELAYS", "DI16 INPUT", "AI4 ANALOG", "RTD4 CH1"
};

void drawSectionLine(int y) { tft.drawFastHLine(8, y, 224, COL_LINE); }

void drawStaticLayout()
{
  tft.startWrite();
  tft.fillScreen(COL_BG);
  tft.setTextPadding(0);
  tft.setTextDatum(lgfx::textdatum_t::middle_center);
  tft.setTextColor(COL_WHITE, COL_BG);
  tft.setFont(&fonts::Font2);
  tft.drawString("NORVI X", 120, 13);
  tft.setFont(&fonts::Font0);
  tft.setTextColor(COL_CYAN, COL_BG);
  tft.drawString("EXPANSION MODULE MONITOR", 120, 29);
  drawSectionLine(41);
  tft.setTextDatum(lgfx::textdatum_t::top_left);
  tft.setTextColor(COL_WHITE, COL_BG);
  tft.drawString("MODULE", 10, 47);
  tft.drawString("STATUS", 170, 47);
  for (int i = 0; i < 5; i++) tft.drawString(moduleLabels[i], 10, 61 + i * 17);
  drawSectionLine(151);
  tft.setTextDatum(lgfx::textdatum_t::middle_center);
  tft.setTextColor(COL_CYAN, COL_BG);
  tft.drawString("DIGITAL I/O", 120, 160);
  drawSectionLine(216);
  tft.drawString("ANALOG / TEMPERATURE", 120, 225);
  tft.endWrite();
}

void initDisplay()
{
  Serial.println("[TFT] Initializing LovyanGFX ST7789...");
  tft.init();
  tft.setRotation(0);
  tft.setColorDepth(16);
  displayReady = true;
  drawStaticLayout();
  Serial.println("[TFT] Display initialized.");
}

void drawDisplay()
{
  if (!displayReady) return;
  RTDRecord rtd = getRTD();
  char line[64];

  bool states[5] =
  {
    q16Initialized && q16WriteValid,
    r8Initialized && r8WriteValid,
    di16Valid,
    ai4Valid[0] || ai4Valid[1] || ai4Valid[2] || ai4Valid[3],
    rtd.valid
  };

  tft.startWrite();
  tft.setFont(&fonts::Font0);
  tft.setTextDatum(lgfx::textdatum_t::top_left);
  tft.setTextPadding(55);
  for (int i = 0; i < 5; i++)
  {
    tft.setTextColor(states[i] ? COL_GREEN : COL_RED, COL_BG);
    tft.drawString(states[i] ? "ONLINE" : "CHECK", 175, 61 + i * 17);
  }

  {
    static const uint8_t rowTask[5] = { TASK_Q16, TASK_R8, TASK_DI16, TASK_AI4, TASK_RTD4 };
    uint8_t activeTask = currentTask;
    uint8_t slotIdx = currentSlotIdx;
    tft.setTextDatum(lgfx::textdatum_t::top_left);
    tft.setTextPadding(150);
    for (int i = 0; i < 5; i++)
    {
      if (rowTask[i] == activeTask) tft.setTextColor(0x0000, 0xFFE0);
      else tft.setTextColor(COL_WHITE, COL_BG);
      tft.drawString(moduleLabels[i], 10, 61 + i * 17);
    }
    tft.setTextDatum(lgfx::textdatum_t::middle_center);
    tft.setTextPadding(236);
    tft.setTextColor(0xFFE0, COL_BG);
    snprintf(line, sizeof(line), "%sSLOT: %u/%u %s",
             TEST_SLOW_MODE ? "TEST 2s  " : "", slotIdx + 1, SLOTS_PER_CYCLE,
             taskNames[activeTask < 6 ? activeTask : 0]);
    tft.drawString(line, 120, 29);

    char strip[48];
    size_t pos = 0;
    strip[0] = '\0';
    for (uint8_t s = 0; s < SLOTS_PER_CYCLE; s++)
    {
      char name[8];
      if (s == 0) snprintf(name, sizeof(name), "RTD4");
      else snprintf(name, sizeof(name), "G%u", s);
      pos += snprintf(strip + pos, sizeof(strip) - pos, s == slotIdx ? "[%s]" : " %s ", name);
    }
    tft.setTextColor(COL_CYAN, COL_BG);
    tft.drawString(strip, 120, 144);
  }

  tft.setTextDatum(lgfx::textdatum_t::middle_center);
  tft.setTextPadding(236);
  tft.setTextColor(COL_WHITE, COL_BG);

  snprintf(line, sizeof(line), "Q16 OUT:%04X FB:%04X %s",
           (unsigned int)q16Command, (unsigned int)q16PinReadback,
           q16VerifyOK ? "PASS" : (q16ReadbackValid ? "FAIL" : "WAIT"));
  tft.drawString(line, 120, 176);

  snprintf(line, sizeof(line), "R8  OUT:%02X FB:%02X %s",
           (unsigned int)r8Command, (unsigned int)r8PinReadback,
           r8VerifyOK ? "PASS" : (r8ReadbackValid ? "FAIL" : "WAIT"));
  tft.drawString(line, 120, 190);

  snprintf(line, sizeof(line), "DI16 IN:%04X CHG:%lu BIT:%04X",
           (unsigned int)di16Inputs, (unsigned long)di16ChangeCount,
           (unsigned int)di16LastChangeMask);
  tft.drawString(line, 120, 204);

  snprintf(line, sizeof(line), "AI4: %d %d %d %d",
           (int)ai4Raw[0], (int)ai4Raw[1], (int)ai4Raw[2], (int)ai4Raw[3]);
  tft.drawString(line, 120, 241);

  if (rtd.valid)
  {
    if (rtd.fault != 0) snprintf(line, sizeof(line), "RTD CH1: FAULT 0x%02X", (unsigned int)rtd.fault);
    else snprintf(line, sizeof(line), "RTD CH1: %.2f C  %.1f Ohm", rtd.temperature, rtd.resistance);
  }
  else snprintf(line, sizeof(line), "RTD CH1: WAITING FOR DATA");
  tft.drawString(line, 120, 257);

  if (randomEnabled) snprintf(line, sizeof(line), "RAND Q16:b%u R8:b%u (#%lu)",
                              lastRandomQ16Bit, lastRandomR8Bit, (unsigned long)randomEventCount);
  else snprintf(line, sizeof(line), "RAND: OFF");
  tft.setTextColor(COL_CYAN, COL_BG);
  tft.drawString(line, 120, 272);

  tft.setTextColor(COL_GREY, COL_BG);
  snprintf(line, sizeof(line), "I2C ERR:%lu OVR:%lu RTDOK:%lu",
           (unsigned long)i2cErrorCount, (unsigned long)slotOverrunCount, (unsigned long)rtdReadCount);
  tft.drawString(line, 120, 287);

  snprintf(line, sizeof(line), "SD:%s WiFi:%s NTP:%s LOG:%lu",
           sdReady ? "OK" : "FAIL",
           WiFi.status() == WL_CONNECTED ? "OK" : "NO",
           ntpSynced ? "OK" : "NO",
           (unsigned long)errorLogCount);
  tft.drawString(line, 120, 299);

  uint32_t uptimeMs = millis() - esp32BootTimeMs;
  uint32_t remainingMs = (uptimeMs >= ESP32_RESTART_INTERVAL_MS) ? 0 : (ESP32_RESTART_INTERVAL_MS - uptimeMs);
  unsigned long upS = (unsigned long)(uptimeMs / 1000UL);
  unsigned long remS = (unsigned long)(remainingMs / 1000UL);
  snprintf(line, sizeof(line), "UP %02lu:%02lu:%02lu  REBOOT %02lu:%02lu:%02lu",
           upS / 3600UL, (upS % 3600UL) / 60UL, upS % 60UL,
           remS / 3600UL, (remS % 3600UL) / 60UL, remS % 60UL);
  tft.drawString(line, 120, 311);

  tft.setTextPadding(0);
  tft.endWrite();
}

void checkAutomaticRestart()
{
  uint32_t uptimeMs = millis() - esp32BootTimeMs;
  if (uptimeMs >= ESP32_RESTART_INTERVAL_MS)
  {
    logInfo("Scheduled 3-hour restart");
    flushLog();
    Serial.println();
    Serial.println("========================================");
    Serial.println("[SYSTEM] THREE-HOUR UPTIME REACHED");
    Serial.println("[SYSTEM] Restarting ESP32...");
    Serial.println("========================================");
    Serial.flush();
    delay(100);
    esp_restart();
  }
}

static const char *resetReasonText(esp_reset_reason_t reason)
{
  switch (reason)
  {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_EXT:       return "external reset";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "panic/exception";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_BROWNOUT:  return "brownout";
    default:                return "other/unknown";
  }
}

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("========================================");
  Serial.println(" NORVI X EXPANSION MODULE LOGGER");
  Serial.println(" 10 ms slots: RTD4 -> 5x(DI16,AI4,Q16,R8)");
  Serial.println(" TIME SOURCE: Wi-Fi + NTP (no RTC)");
  Serial.println(" Timestamp format: dd/mm/yy hh:mm:ss");
  Serial.println(" AUTOMATIC RESTART: EVERY 3 HOURS");
  Serial.println("========================================");

  if (portTICK_PERIOD_MS != 1)
    Serial.println("[WARNING] FreeRTOS tick is not 1 ms; 10 ms slot timing will be coarse.");

  {
    Preferences prefs;
    if (prefs.begin("norvix", true)) { bootCount = prefs.getUInt("boot", 0); prefs.end(); }
  }

  pinMode(R8_RESET_PIN, OUTPUT);
  digitalWrite(R8_RESET_PIN, HIGH);
  delay(10);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQUENCY);
  Wire.setTimeOut(5);
  Serial.printf("I2C initialized: SDA=%d SCL=%d Frequency=%d Hz\n", I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQUENCY);

  // ---- 1. Blocking Wi-Fi connect ----
  startWifi();
  Serial.print("[WiFi] Waiting for connection");
  uint32_t wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - wifiStart) < BOOT_WIFI_TIMEOUT_MS)
  {
    Serial.print(".");
    delay(500);
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("[WiFi] Connection FAILED. Timestamps will be UPTIME only.");
    ntpSynced = false;
  }
  else
  {
    Serial.printf("[WiFi] Connected. IP: %s\n", WiFi.localIP().toString().c_str());

    // ---- 2. Blocking NTP sync ----
    Serial.print("[NTP] Waiting for sync");
    configTime(NTP_GMT_OFFSET, NTP_DST_OFFSET, NTP_SERVER);
    struct tm timeinfo;
    uint32_t ntpStart = millis();
    bool synced = false;

    while ((millis() - ntpStart) < BOOT_NTP_TIMEOUT_MS)
    {
      if (getLocalTime(&timeinfo, 200))
      {
        synced = true;
        ntpSynced = true;
        lastNtpSyncMs = millis();
        ntpSyncCount++;

        char stamp[24];
        epochToString((uint32_t)time(nullptr), stamp, sizeof(stamp));
        Serial.printf("\n[NTP] Synced: %s\n", stamp);
        break;
      }
      Serial.print(".");
      delay(500);
    }

    if (!synced)
    {
      Serial.println("\n[NTP] Sync FAILED. Timestamps will be UPTIME only.");
      ntpSynced = false;
    }
  }

  // ---- 3. NOW initialize SD with correct clock (if synced) ----
  initSDCard();

  {
    char bootText[LOG_MSG_LEN];
    snprintf(bootText, sizeof(bootText), "BOOT #%lu, reset reason: %s",
             (unsigned long)bootCount, resetReasonText(esp_reset_reason()));
    logInfo(bootText);
  }

  // ---- 4. Module init ----
  Serial.println(initQ16()  ? "X-Q16 initialization OK"  : "X-Q16 initialization ERROR");
  Serial.println(initR8()   ? "X-R8 initialization OK"   : "X-R8 initialization ERROR");
  Serial.println(initDI16() ? "X-DI16 initialization OK" : "X-DI16 initialization ERROR");
  Serial.println(initAI4()  ? "X-AI4 initialization OK"  : "X-AI4 initialization ERROR");
  Serial.println(initRTD4() ? "X-RTD4 initialization OK" : "X-RTD4 initialization ERROR");

  initDisplay();
  delay(RTD_STARTUP_DELAY_MS);

  Serial.println();
  Serial.println("Schedule (10 ms per slot):");
  Serial.println("  RTD4 -> G -> G -> G -> G -> G -> RTD4 -> ...");
  Serial.println("  G = DI16 -> AI4 (1 ch/slot, pipelined) -> Q16 -> R8");
  Serial.println();
  Serial.println("Serial commands: R8=0F  Q16=00FF  STATUS");
  Serial.printf("[SD] Error log (append, never deleted): %s\n", ERROR_LOG_FILE);
  Serial.printf("[NTP] Resync every %lu minutes\n", (unsigned long)(NTP_RESYNC_INTERVAL_MS / 60000UL));

  flushLog();

  esp32BootTimeMs = millis();
  lastStatusTimeMs = millis();
  lastDisplayUpdateMs = millis();
  lastRandomMs = millis();

  xTaskCreatePinnedToCore(i2cSchedulerTask, "i2cSched", SCHEDULER_STACK, nullptr,
                          SCHEDULER_PRIORITY, nullptr, SCHEDULER_CORE);

  Serial.println("[SYSTEM] I2C scheduler started. Three-hour restart timer started.");
}

void loop()
{
  //checkAutomaticRestart();
  processSerialCommands();
  serviceNtp();
  randomActivity();
  announceOutputWrites();
  announceTaskOrder();
  flushLog();
  sdRetryIfNeeded();

  if (statusRequested) { statusRequested = false; printStatus(); }

  if ((millis() - lastStatusTimeMs) >= STATUS_PRINT_MS)
  {
    lastStatusTimeMs = millis();
    printSummary();
  }

  if (displayReady && (millis() - lastDisplayUpdateMs) >= DISPLAY_UPDATE_MS)
  {
    lastDisplayUpdateMs = millis();
    drawDisplay();
  }

  delay(5);
}
```

## Expected Output
On the Serial Monitor (115200 baud):
- Start-up banner `NORVI X EXPANSION MODULE LOGGER` and `I2C initialized: SDA=8 SCL=9 Frequency=100000 Hz`
- Wi-Fi: `[WiFi] Connecting to <SSID> ...`, progress dots, then `[WiFi] Connected. IP: ...`
- NTP: `[NTP] Synced: dd/mm/yy hh:mm:ss` (this line prints UTC, see Common Issues)
- SD: `[SD] Card initialized. Size: ... MB` (or `[SD ERROR] SD initialization failed. Logging to Serial only.`)
- Module initialisation: `X-Q16 initialization OK`, `X-R8 initialization OK`, `X-DI16 initialization OK`, `X-AI4 initialization OK`, `X-RTD4 initialization OK` (or `... ERROR`)
- Schedule description, the serial command help line, then `[SYSTEM] I2C scheduler started. Three-hour restart timer started.`
- Log lines such as `[INFO] dd/mm/yy hh:mm:ss | BOOT #0, reset reason: power-on`
- Once per second, a summary line, for example:
  `[t=42s] Q16 0204/0204 OK | R8 12/12 OK | DI16 FFFF chg=0 | AI4 0 0 0 0 | RTD 25.31C | I2Cerr=0 ovr=0 | WiFi:UP NTP:OK`
- Whenever an output is written: `[Q16] Output update: 0x0204 (writes=N)` and `[R8] Output update: 0x12 (writes=N)`. These appear about once a second because of the random activity.
- `STATUS` prints the full report: per-module state, scheduler timing (last/max execution time, min/max slot interval, overruns), all error counters, SD/Wi-Fi/NTP state, log counters, boot number, uptime and time to restart.

On the TFT display:
- Header `NORVI X`, `EXPANSION MODULE MONITOR`, and the active scheduler slot (for example `SLOT: 3/6 AI4`).
- A module list (Q16 OUTPUT, R8 RELAYS, DI16 INPUT, AI4 ANALOG, RTD4 CH1) with `ONLINE` (green) or `CHECK` (red); the row of the task currently running is highlighted in yellow.
- A slot strip such as `[RTD4] G1  G2  G3  G4  G5`.
- DIGITAL I/O: Q16 and R8 command (OUT) vs feedback (FB) with PASS/FAIL/WAIT, DI16 state, change count and last changed bits.
- ANALOG / TEMPERATURE: AI4 raw values and the RTD CH1 temperature and resistance (or `FAULT 0x..` / `WAITING FOR DATA`).
- Footer: random-activity bits, I2C error / overrun / RTD read counters, SD / Wi-Fi / NTP status with the logged-error count, and uptime plus restart countdown.

On the SD card: `/error_log.csv` with the header `timestamp,type,message`, followed by one row per `INFO` or `ERROR` event, appended across restarts.

## Trouble Shooting
| Symptom | Likely Cause | Fix |
|---|---|---|
| Timestamps show `UPTIME+Ns` | Wi-Fi or NTP failed during boot, or the clock is not synced yet | Enter the correct `WIFI_SSID` / `WIFI_PASSWORD`, check internet access and `NTP_SERVER`. The sketch reconnects every 10 s and resyncs when Wi-Fi returns |
| `[WiFi] Connection FAILED` | Wrong credentials (the sketch ships with placeholders) or the access point is out of range | Edit the two `#define`s at the top of the sketch |
| `SD initialization failed` / `SD:FAIL` on the display | No card, bad card, or SPI wiring problem (CS = GPIO 42) | Insert a FAT-formatted card. The sketch retries mounting every 10 s |
| `X-... initialization failed` / `device not responding` | Module not connected, or wrong I2C address (the X-Q16 address defaults to `0x23`) | Check the module connections and run an I2C scan. Set `Q16_ADDR` to the address of your hardware |
| `X-Q16/X-R8 output readback mismatch` | The pin level read back differs from the value written (load, short, or wiring on the output) | Disconnect the load and check the output wiring |
| `I2C slot execution exceeded 10 ms` | I2C bus errors or a stuck bus make a slot take longer than 10 ms | Check pull-ups and wiring, and use `STATUS` to see which module has errors |
| `X-RTD4 CH1 CRC validation failed` / `did not contain CH1` | X-RTD4 communication problem, or CH1 is not returned in the response | Check the X-RTD4 connection and the PT100 probe on CH1 |
| An output set with `R8=..` or `Q16=..` changes again within a second | The random activity toggles a random Q16 and R8 bit every 1 s | Set `randomEnabled` to `false` in the sketch |
| The ESP32 does not restart after 3 hours | The call `checkAutomaticRestart();` is commented out in `loop()` | Remove the `//` in front of the call |
| `Boot number` always shows 0 | The sketch only reads the `boot` value from NVS (namespace `norvix`) and never writes it | Add code that increments and stores the value if a boot counter is needed |
| Log timestamps are 5 h 30 min ahead of the `[NTP] Synced:` line | The synced message prints the raw UTC time; `makeTimestamp()` adds +5 h 30 min by hand for the log and CSV | Keep this in mind when comparing times. Changing `NTP_GMT_OFFSET` does not change the log timestamps; edit the correction in `makeTimestamp()` instead |
| AI4 values look like large integers, not volts | Values are raw ADS1115 counts (PGA +/-2.048 V, 16-bit signed) | Convert in your own code: volts = raw x 2.048 / 32768 |
| Display colours wrong or inverted | Panel invert / RGB order differ on the panel in use | Toggle `cfg.invert` or `cfg.rgb_order` in the `LGFX` class |
| Upload fails / board not detected | Wrong Board/Tools settings | Match the settings table above (ESP32S3 Dev Module, UART0 / Hardware CDC, 16MB flash, Huge APP partition) |