# Norvi Library for NORVI-XN

Norvi is the Arduino library for the NORVI-XN. Your sketch sends readings and alerts to your own cloud, and receives commands and settings from it. You call `Norvi.publish()` with a name and a value, and the OTA & Communication Manager handles the connection underneath.

Your code -> OTA & Communication Manager -> your cloud

This library works with the NORVI-XN only.

## What the library does

| Feature | Functions |
| --- | --- |
| Send a reading | `Norvi.publish()` |
| Send a reading with a unit | `Norvi.publish(name, value, unit)` |
| Send several readings at once | `Norvi.publish(String json)` |
| Send a variable automatically | `Norvi.watch()` |
| Send an alert | `Norvi.alert()` |
| Receive a command and answer it | `Norvi.onCommand()`, `Norvi.setResultMessage()` |
| Receive a setting | `Norvi.onSetting()`, `Norvi.setting()`, `Norvi.settingFloat()` |
| Read the time, connection and device ID | `Norvi.time()`, `Norvi.timeValid()`, `Norvi.connected()`, `Norvi.deviceId()` |
| Start and run the library | `Norvi.begin()` (optional), `Norvi.loop()` |

## Use in Neural Studio

The Norvi library is already included in Neural Studio. There is nothing to install. Add `#include <Norvi.h>` to your sketch and call the functions below.

## Install in the Arduino IDE

1. Copy the `Norvi` folder into your Arduino `libraries` folder, or choose Sketch > Include Library > Add .ZIP Library and select the ZIP file.
2. Restart the Arduino IDE.
3. Select your NORVI-XN board, then open File > Examples > Norvi. Five examples are included: `PublishExample`, `WatchExample`, `AlertExample`, `CommandExample` and `SettingExample`.

## Board settings

Before you compile and upload, set **USB CDC On Boot** to **Disabled**. In the Arduino IDE it is under Tools > USB CDC On Boot. Check it every time you build, and again after you select or change the board.

If USB CDC On Boot is enabled, the library cannot reach your cloud. Commands and settings never arrive, `Norvi.connected()` stays false, `Norvi.time()` stays 0, `Norvi.deviceId()` stays empty, and Neural Insight shows `-408 no response from device program` for your commands. Set it to Disabled, then compile and upload the sketch again.

## Quick start

```cpp
#include <Norvi.h>

void setup() {
  Norvi.begin(115200);
}

void loop() {
  Norvi.loop();
  Norvi.publish("tank_level", 72.5f);
  delay(1000);
}
```

`tank_level` is an example. Use any field name you like. `Norvi.begin(115200);` starts the serial port. If your sketch already has `Serial.begin(115200);`, you do not need it. Call `Norvi.loop()` on every pass of `loop()`.

## Start and run the library

| Function | What it does |
| --- | --- |
| `Norvi.begin(115200)` | Starts the Serial port at that speed. Optional: use it or `Serial.begin(115200);`, you do not need both. |
| `Norvi.begin(port)` | `Norvi.begin()` is optional. If your sketch already has `Serial.begin(115200);`, you do not need it. Your own `Serial.print()` messages work as normal. |
| `Norvi.loop()` | Call it on every pass of `loop()`. It receives commands and settings, sends watched values and updates the time, connection and device ID. Keep `loop()` free of long delays. |

## Send a reading

All `publish()` functions return `true` when the reading was accepted and `false` when it was not.

| Function | Value |
| --- | --- |
| `Norvi.publish(name, int)` | Whole number (also `long`, `unsigned`, `unsigned long`) |
| `Norvi.publish(name, float)` | Decimal number (also `double`), sent with 6 decimals |
| `Norvi.publish(name, bool)` | True or false |
| `Norvi.publish(name, String)` | Text |
| `Norvi.publish(name, value, unit)` | A number with a unit, for example `Norvi.publish("temperature", 23.5f, "C")` |
| `Norvi.publish(String json)` | Several fields in one JSON object |

### Sending several values at once

```cpp
Norvi.publish(String("{\"pressure\":1012,\"alarm\":false}"));
```

Every key in the JSON object must be a valid field name, and the whole object must be valid JSON. Otherwise nothing is sent and the call returns `false`.

## Watch a variable

`Norvi.watch()` sends a variable for you, so you do not call `publish()` yourself.

```cpp
int motorSpeed = 0;
float temperature = 23.5f;

void setup() {
  Norvi.begin(115200);
  Norvi.watch("motor_speed", motorSpeed, 5);
  Norvi.watch("temperature", temperature, 10, 0.5f, "C");
}

void loop() {
  Norvi.loop();
}
```

`Norvi.watch(name, variable, everySeconds, changeDelta, unit)`

- `variable` is an `int`, `float` or `bool` variable. Norvi reads it each time `loop()` runs.
- `everySeconds` is how often the value is sent. The smallest interval is 5 seconds.
- `changeDelta` (optional) sends the value sooner when it has changed by at least this amount.
- `unit` (optional) is the unit, for example `"C"`.
- The first value is sent right away. Values that are due together go out in one message.
- Up to 8 watched variables. The call returns `false` if the name or unit is not valid or all 8 are in use.

## Send an alert

```cpp
Norvi.alert("tank_low", "Tank level is low", NORVI_WARN);
```

`Norvi.alert(key, message, level)`

- `key` names the alert. Use 1 to 32 letters, digits or `_`.
- `message` is 1 to 120 printable ASCII characters. A quotation mark is changed to `'` and a backslash to `/`.
- `level` is `NORVI_INFO`, `NORVI_WARN` or `NORVI_CRITICAL`.
- The same key can be sent once every 60 seconds, and at most 4 alerts are sent in any 60 seconds.
- Returns `true` when the alert was sent and `false` when it was not.

## Receive a command

```cpp
bool relayOn = false;

void setup() {
  Norvi.begin(115200);
  Norvi.onCommand("relay", [](const String& argument) {
    relayOn = argument == "on";
    Norvi.setResultMessage(relayOn ? "relay on" : "relay off");
    return 0;
  });
}

void loop() {
  Norvi.loop();
}
```

- `Norvi.onCommand(name, handler)` registers a command. The name is 1 to 32 letters, digits or `_`. Up to 8 commands.
- The handler receives the argument as a `String` (up to 256 characters) and returns a whole number. Return `0` for success and any other number for an error.
- `Norvi.setResultMessage(text)` sets the message sent back with the result (up to 120 printable ASCII characters). Without it the message is `ok` for 0 and `error` for any other result.
- A command that is not registered is answered with result `-404` and the message `unknown command`. A command that arrives twice runs once.
- The handler runs inside `Norvi.loop()`, so keep it short.

## Receive a setting

```cpp
float setpoint = 0;
String mode;
bool enabled = false;

void setup() {
  Norvi.begin(115200);
  Norvi.onSetting("setpoint", [](float value) { setpoint = value; });
  Norvi.onSetting("mode", [](const String& value) { mode = value; });
  Norvi.onSetting("enabled", [](bool value) { enabled = value; });
}

void loop() {
  Norvi.loop();
}
```

| Function | What it does |
| --- | --- |
| `Norvi.onSetting(name, handler)` | Calls your handler each time a new value arrives. The handler takes a `String`, `float`, `int` or `bool`. The name is 1 to 32 letters, digits or `_`. Up to 16 settings. |
| `Norvi.setting(name, fallback)` | Returns the last value received as text, or the fallback (empty by default) if none has arrived. |
| `Norvi.settingFloat(name, fallback)` | Returns the last value received as a decimal number, or the fallback. |

`setting()` and `settingFloat()` work for names you registered with `onSetting()`. A setting value can be up to 128 characters. A `bool` setting is true for `true` or `1`.

## Time, connection and device ID

| Function | What it does |
| --- | --- |
| `Norvi.time()` | Current time in seconds (Unix time). Returns `0` until the time is known. Call it once to start the request. |
| `Norvi.timeValid()` | `true` once the time is known. |
| `Norvi.connected()` | `true` when the NORVI-XN is connected to the cloud. |
| `Norvi.deviceId()` | The device ID as text. Empty until the NORVI-XN has answered. |

These need `Norvi.loop()` to run, because the answers arrive through it. Call `time()`, `connected()` and `deviceId()` at least once, because the call is what asks the NORVI-XN. The first answer can take a few seconds.

## Field names and limits

| Item | Rule |
| --- | --- |
| Field name | 1 to 64 characters. Start with a letter, then use letters, digits or `_`. Must not start with `ni`, `fw`, `rst`, `cmd`, `log` or `ota` (any case). |
| Unit | 1 to 16 printable characters. No quotation mark or backslash. |
| Alert key, command name, setting name | 1 to 32 letters, digits or `_`. |
| Publish rate | Up to 10 per second. |
| Message size | Up to 1024 bytes. |
| Watched variables | 8, at least 5 seconds apart. |
| Commands, settings | 8 commands, 16 settings. |
| Alerts | Same key once per 60 seconds, 4 per 60 seconds. |
| Command argument, setting value, result message | 256, 128 and 120 characters. |

If readings are sent faster than 10 per second, the extra ones are dropped. The next reading that goes through carries a `_dropped` field with the number that were lost.

## Examples

Five examples are included under File > Examples > Norvi: `PublishExample`, `WatchExample`, `AlertExample`, `CommandExample` and `SettingExample`.

## Function reference

Each function is described below with what it does, its parameters, what it returns, and an example.

### Starting the library

#### `Norvi.begin()`

```cpp
void Norvi.begin(unsigned long baud)
void Norvi.begin(Stream& port = Serial)
```

Starts the serial port for the library. It is optional. The library uses `Serial` by default, so if your sketch already has `Serial.begin(115200);` you do not need `Norvi.begin()` at all. Use `Norvi.begin(115200);` when you want the library to start `Serial` for you, or `Norvi.begin(port)` to use a different serial port.

| Parameter | Description |
| --- | --- |
| `baud` | Serial speed. Use `115200`. |
| `port` | A serial port you have already started. If you leave it out, `Serial` is used. |

**Returns:** Nothing.

**Notes:**

- Use either `Norvi.begin(115200);` or `Serial.begin(115200);`. You do not need both.
- You can use `Serial.print()` and `Serial.println()` for your own messages as normal.

**Example:**

```cpp
// Option 1: let the library start Serial
void setup() {
  Norvi.begin(115200);
}

// Option 2: start Serial yourself, no Norvi.begin() needed
void setup() {
  Serial.begin(115200);
}
```

#### `Norvi.loop()`

```cpp
void Norvi.loop()
```

Keeps the library running. It reads what the NORVI-XN sends, sends watched values that are due, runs your command and setting handlers, and keeps the time, connection state and device ID up to date.

**Returns:** Nothing.

**Notes:**

- Call it on every pass of `loop()`.
- Commands, settings, `watch()`, `time()`, `connected()` and `deviceId()` all stop working if `loop()` is not called.
- Keep your own code in `loop()` short. Avoid long `delay()` calls, because nothing is received while the sketch waits.

**Example:**

```cpp
void loop() {
  Norvi.loop();
}
```

### Sending data

#### `Norvi.publish(name, value)`

```cpp
bool Norvi.publish(const char* name, int value)
bool Norvi.publish(const char* name, long value)
bool Norvi.publish(const char* name, unsigned int value)
bool Norvi.publish(const char* name, unsigned long value)
bool Norvi.publish(const char* name, float value)
bool Norvi.publish(const char* name, double value)
bool Norvi.publish(const char* name, bool value)
bool Norvi.publish(const char* name, const String& value)
```

Sends one reading to your cloud under a field name that you choose. The value can be a whole number, a decimal number, true or false, or text. Decimal numbers are sent with 6 decimals.

| Parameter | Description |
| --- | --- |
| `name` | The field name, for example `tank_level`. See Field names and limits. |
| `value` | The reading. A whole number, a decimal number, `true` or `false`, or a `String`. |

**Returns:** `true` when the reading was accepted for sending. `false` when the field name is not valid, the message is too large, or you are sending faster than 10 readings per second.

**Notes:**

- The field appears in Insight under the name you used.
- To send text, wrap it in `String("...")`. A plain quoted text such as `"ready"` is treated as true/false by the compiler.
- Publish no faster than 10 times per second. Extra readings are dropped, and the next reading that goes through carries a `_dropped` field with the number that were lost.

**Example:**

```cpp
Norvi.publish("count", 42);
Norvi.publish("flow_rate", 3.8f);
Norvi.publish("running", true);
Norvi.publish("status", String("ready"));
```

#### `Norvi.publish(name, value, unit)`

```cpp
bool Norvi.publish(const char* name, int value, const char* unit)
bool Norvi.publish(const char* name, long value, const char* unit)
bool Norvi.publish(const char* name, unsigned int value, const char* unit)
bool Norvi.publish(const char* name, unsigned long value, const char* unit)
bool Norvi.publish(const char* name, float value, const char* unit)
bool Norvi.publish(const char* name, double value, const char* unit)
```

Sends a numeric reading together with its unit, for example `23.5` and `"C"`. The unit is shown next to the value in your cloud.

| Parameter | Description |
| --- | --- |
| `name` | The field name. |
| `value` | A whole or decimal number. |
| `unit` | The unit, 1 to 16 printable characters, with no quotation mark or backslash. |

**Returns:** `true` when accepted. `false` when the name or unit is not valid, or the rate limit is reached.

**Notes:**

- Units work with numbers only. Text and `true`/`false` values have no unit.

**Example:**

```cpp
Norvi.publish("temperature", 23.5f, "C");
```

#### `Norvi.publish(json)`

```cpp
bool Norvi.publish(const String& jsonObject)
```

Sends several fields in one call. You give a JSON object, which is a list of names and values written inside curly braces. All the fields travel in a single message, which is faster than calling `publish()` once per field.

| Parameter | Description |
| --- | --- |
| `json` | A JSON object, for example `{"pressure":1012,"alarm":false}`. Every key must be a valid field name. |

**Returns:** `true` when accepted. `false` when the JSON is not valid, a key is not a valid field name, or the message is larger than 1024 bytes.

**Notes:**

- In C++ code, write each quotation mark inside the text as `\"`.

**Example:**

```cpp
Norvi.publish(String("{\"pressure\":1012,\"alarm\":false}"));
```

#### `Norvi.watch()`

```cpp
bool Norvi.watch(const char* name, int& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr)
bool Norvi.watch(const char* name, float& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr)
bool Norvi.watch(const char* name, bool& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr)
```

Tells the library to send a variable for you, so you do not call `publish()` yourself. The library reads the variable every time `loop()` runs and sends it on a schedule, and also sooner when it has changed.

| Parameter | Description |
| --- | --- |
| `name` | The field name. |
| `variable` | Your `int`, `float` or `bool` variable. The library reads its current value each time. |
| `everySeconds` | How often to send it. The smallest value is 5. A smaller number is raised to 5. |
| `changeDelta` | Optional. Send sooner when the value has moved by at least this much since the last send. |
| `unit` | Optional. The unit, for example `"C"`. |

**Returns:** `true` when the watch was set up. `false` when the name or unit is not valid, or all 8 watch slots are used.

**Notes:**

- Up to 8 variables can be watched.
- The first value is sent immediately.
- A `bool` variable is sent as `true` or `false`.
- Watched values also count towards the limit of 10 messages per second.
- Values that are due at the same time go out together in one message.
- The variable must stay in memory. Use a global variable.

**Example:**

```cpp
int motorSpeed = 0;
float temperature = 23.5f;

void setup() {
  Norvi.begin(115200);
  Norvi.watch("motor_speed", motorSpeed, 5);
  Norvi.watch("temperature", temperature, 10, 0.5f, "C");
}
```

#### `Norvi.alert()`

```cpp
bool Norvi.alert(const char* key, const char* message, level)
```

Raises an alert that appears in Insight and can be sent to the people you chose by email. Use it for events that need attention, such as a low tank level.

| Parameter | Description |
| --- | --- |
| `key` | A short name for this kind of alert. 1 to 32 letters, digits or `_`. |
| `message` | The text people will read. 1 to 120 printable ASCII characters. A quotation mark is changed to `'` and a backslash to `/`. |
| `level` | `NORVI_INFO` for information, `NORVI_WARN` for a warning, or `NORVI_CRITICAL` for a serious problem. |

**Returns:** `true` when the alert was sent. `false` when it was blocked or not valid.

**Notes:**

- The same key can be sent only once every 60 seconds.
- At most 4 alerts can be sent in any 60 seconds.
- A blocked alert is not queued. Call it again later if the problem is still there.

**Example:**

```cpp
Norvi.alert("tank_low", "Tank level is low", NORVI_WARN);
```

### Receiving commands and settings

#### `Norvi.onCommand()`

```cpp
bool Norvi.onCommand(const char* name, std::function<int(const String&)> handler)
```

Registers a command that your cloud can send to the NORVI-XN, for example switching a relay. When the command arrives, the library calls your handler and sends the result back to the cloud.

| Parameter | Description |
| --- | --- |
| `name` | The command name, 1 to 32 letters, digits or `_`. It must match the name in your cloud. |
| `handler` | Your function. It receives the argument as a `String` (up to 256 characters) and returns a whole number. Return `0` for success and any other number for an error. A lambda or a normal function both work. |

**Returns:** `true` when registered. `false` when the name is not valid or all 8 commands are used.

**Notes:**

- Up to 8 commands can be registered.
- The handler runs inside `Norvi.loop()`, so keep it short.
- A command with an argument longer than 256 characters is ignored.
- A command that arrives twice (the same command ID) runs only once. The last 8 command IDs are remembered.
- A command that is not registered is answered with result `-404` and the message `unknown command`.

**Example:**

```cpp
bool relayOn = false;

void setup() {
  Norvi.begin(115200);
  Norvi.onCommand("relay", [](const String& argument) {
    relayOn = argument == "on";
    return 0;
  });
}
```

#### `Norvi.setResultMessage()`

```cpp
void Norvi.setResultMessage(const char* text)
```

Sets the message that is sent back to the cloud with a command result. Call it inside a command handler.

| Parameter | Description |
| --- | --- |
| `text` | The message, up to 120 printable ASCII characters. |

**Returns:** Nothing.

**Notes:**

- If you do not set a message, `ok` is sent when the handler returns `0`, and `error` for any other number.

**Example:**

```cpp
Norvi.setResultMessage(relayOn ? "relay on" : "relay off");
```

#### `Norvi.onSetting()`

```cpp
bool Norvi.onSetting(const char* name, handler)   // handler takes String, float, int or bool
```

Registers a setting that you can change from your cloud, such as a set point. Each time a new value arrives, the library calls your handler with it. Choose the handler type that fits the value: text, decimal number, whole number, or true/false.

| Parameter | Description |
| --- | --- |
| `name` | The setting name, 1 to 32 letters, digits or `_`. It must match the name in your cloud. |
| `handler` | Your function or lambda. Its argument type decides how the value is read: `String`, `float` (or `double`), `int` (or `long`) or `bool`. A value longer than 128 characters is ignored. A `bool` setting is `true` for `true` or `1`. |

**Returns:** `true` when registered. `false` when the name is not valid or all 16 settings are used.

**Notes:**

- Up to 16 settings can be registered.
- If the handler takes anything other than these four types, the sketch does not compile.
- The handler runs inside `Norvi.loop()`.
- The library also keeps the last value, which you can read with `setting()` and `settingFloat()`.

**Example:**

```cpp
float setpoint = 0;

void setup() {
  Norvi.begin(115200);
  Norvi.onSetting("setpoint", [](float value) { setpoint = value; });
}
```

#### `Norvi.setting()`

```cpp
String Norvi.setting(const char* name, const char* fallback = "")
```

Returns the last value received for a setting, as text. Use it when you want to read a setting at any time, instead of waiting for the handler.

| Parameter | Description |
| --- | --- |
| `name` | A setting name that you registered with `onSetting()`. |
| `fallback` | What to return if no value has arrived yet. The default is empty text. |

**Returns:** The last value as a `String`, or the fallback if no value has arrived yet.

**Notes:**

- Works only for names registered with `onSetting()`.

**Example:**

```cpp
String mode = Norvi.setting("mode", "auto");
```

#### `Norvi.settingFloat()`

```cpp
float Norvi.settingFloat(const char* name, float fallback)
```

Returns the last value received for a setting, as a decimal number.

| Parameter | Description |
| --- | --- |
| `name` | A setting name that you registered with `onSetting()`. |
| `fallback` | What to return if no value has arrived yet. |

**Returns:** The last value as a `float`, or the fallback if no value has arrived yet.

**Notes:**

- Works only for names registered with `onSetting()`.

**Example:**

```cpp
float setpoint = Norvi.settingFloat("setpoint", 20.0f);
```

### Time, connection and device ID

#### `Norvi.time()`

```cpp
uint32_t Norvi.time()
```

Returns the current time as known by the NORVI-XN, in seconds (Unix time, the number of seconds since 1 January 1970). The first call also asks the NORVI-XN for the time.

**Returns:** The time in seconds, or `0` until the time is known.

**Notes:**

- Call `time()` at least once, so that the library asks for the time. `timeValid()` alone does not ask.
- The library asks again every 30 seconds until the time is known, then every 300 seconds. In between, it counts up by itself.
- Needs `Norvi.loop()` to run, because the answer arrives through it.

**Example:**

```cpp
uint32_t now = Norvi.time();
if (Norvi.timeValid()) {
  // now holds the time in seconds
}
```

#### `Norvi.timeValid()`

```cpp
bool Norvi.timeValid()
```

Tells you whether the time is known yet.

**Returns:** `true` once the NORVI-XN has given the time, otherwise `false`.

**Notes:**

- It does not ask for the time. Call `Norvi.time()` to start the request.

**Example:**

```cpp
Norvi.time();
if (Norvi.timeValid()) { /* time is ready */ }
```

#### `Norvi.connected()`

```cpp
bool Norvi.connected()
```

Tells you whether the NORVI-XN is connected to the cloud.

**Returns:** `true` when connected, otherwise `false`.

**Notes:**

- Each call asks the NORVI-XN, at most once every 5 seconds, so the answer is never older than a few seconds.
- The first call returns `false` until the answer arrives.
- Needs `Norvi.loop()` to run, because the answer arrives through it.

**Example:**

```cpp
if (!Norvi.connected()) {
  // wait or show a warning light
}
```

#### `Norvi.deviceId()`

```cpp
String Norvi.deviceId()
```

Returns the ID of this device, for example `NORVI-XN-000005`.

**Returns:** The device ID as a `String`. It is empty until the NORVI-XN has answered. Each call asks again, at most once every 30 seconds, until it does.

**Notes:**

- Call `deviceId()` at least once to start the request.
- Needs `Norvi.loop()` to run, because the answer arrives through it.

**Example:**

```cpp
String id = Norvi.deviceId();
if (id.length() > 0) { /* ready */ }
```

## Version and license

Version 1.1.1. MIT License. See the LICENSE file. Copyright (c) 2026 Norvi Controllers.
