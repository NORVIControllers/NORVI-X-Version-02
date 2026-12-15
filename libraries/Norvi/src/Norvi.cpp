#include "Norvi.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {
bool isWhitespace(char value) { return value == ' ' || value == '\t' || value == '\r' || value == '\n'; }
void skipWhitespace(const char*& cursor) { while (*cursor && isWhitespace(*cursor)) ++cursor; }

bool consumeJsonString(const char*& cursor) {
  if (*cursor++ != '"') return false;
  while (*cursor) {
    const char value = *cursor++;
    if (value == '"') return true;
    if (value == '\\') {
      if (!*cursor) return false;
      const char escaped = *cursor++;
      if (escaped == 'u') {
        for (int index = 0; index < 4; ++index) {
          const char hex = *cursor++;
          if (!((hex >= '0' && hex <= '9') || (hex >= 'a' && hex <= 'f') || (hex >= 'A' && hex <= 'F'))) return false;
        }
      } else if (!(escaped == '"' || escaped == '\\' || escaped == '/' || escaped == 'b' || escaped == 'f' || escaped == 'n' || escaped == 'r' || escaped == 't')) return false;
    } else if (static_cast<unsigned char>(value) < 0x20) return false;
  }
  return false;
}

bool consumeJsonValue(const char*& cursor);
bool consumeJsonObject(const char*& cursor) {
  if (*cursor++ != '{') return false;
  skipWhitespace(cursor);
  if (*cursor == '}') { ++cursor; return true; }
  while (*cursor) {
    if (!consumeJsonString(cursor)) return false;
    skipWhitespace(cursor);
    if (*cursor++ != ':') return false;
    skipWhitespace(cursor);
    if (!consumeJsonValue(cursor)) return false;
    skipWhitespace(cursor);
    if (*cursor == '}') { ++cursor; return true; }
    if (*cursor++ != ',') return false;
    skipWhitespace(cursor);
  }
  return false;
}
bool consumeJsonArray(const char*& cursor) {
  if (*cursor++ != '[') return false;
  skipWhitespace(cursor);
  if (*cursor == ']') { ++cursor; return true; }
  while (*cursor) {
    if (!consumeJsonValue(cursor)) return false;
    skipWhitespace(cursor);
    if (*cursor == ']') { ++cursor; return true; }
    if (*cursor++ != ',') return false;
    skipWhitespace(cursor);
  }
  return false;
}
bool consumeJsonPrimitive(const char*& cursor) {
  const char* start = cursor;
  while (*cursor && !isWhitespace(*cursor) && *cursor != ',' && *cursor != ']' && *cursor != '}') ++cursor;
  if (cursor == start) return false;
  String value;
  while (start != cursor) value += *start++;
  if (value == "true" || value == "false" || value == "null") return true;
  value.toFloat();
  return value.length() > 0 && (value[0] == '-' || (value[0] >= '0' && value[0] <= '9'));
}
bool consumeJsonValue(const char*& cursor) {
  if (*cursor == '"') return consumeJsonString(cursor);
  if (*cursor == '{') return consumeJsonObject(cursor);
  if (*cursor == '[') return consumeJsonArray(cursor);
  return consumeJsonPrimitive(cursor);
}
} // namespace

NorviClass Norvi;

bool NorviClass::validateFieldName(const char* name) const {
  if (!name || !name[0]) return false;
  size_t length = 0;
  while (name[length]) {
    if (++length > 64) return false;
    const char value = name[length - 1];
    const bool letter = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z');
    const bool digit = value >= '0' && value <= '9';
    if ((length == 1 && !letter) || (length > 1 && !letter && !digit && value != '_')) return false;
  }
  String normalized(name);
  normalized.toLowerCase();
  const char* reserved[] = {"ni", "fw", "rst", "cmd", "log", "ota"};
  for (const char* prefix : reserved) if (normalized.startsWith(prefix)) return false;
  return true;
}

String NorviClass::escapeJsonString(const char* value) const {
  String escaped = "\"";
  for (size_t index = 0; value && value[index]; ++index) {
    const char current = value[index];
    if (current == '"' || current == '\\') { escaped += '\\'; escaped += current; }
    else if (current == '\n') escaped += "\\n";
    else if (current == '\r') escaped += "\\r";
    else if (current == '\t') escaped += "\\t";
    else if (static_cast<unsigned char>(current) < 0x20) return String();
    else escaped += current;
  }
  escaped += '"';
  return escaped;
}

bool NorviClass::allowPublish() {
  const unsigned long now = millis();
  if (!clockInitialized_) { clockInitialized_ = true; lastRefillMs_ = now; tokens_ = TOKEN_CAPACITY; }
  else {
    const unsigned long elapsed = now - lastRefillMs_;
    tokens_ = min(TOKEN_CAPACITY, tokens_ + (static_cast<float>(elapsed) * RATE_PER_SECOND / 1000.0f));
    lastRefillMs_ = now;
  }
  if (tokens_ < 1.0f) { ++dropped_; return false; }
  tokens_ -= 1.0f;
  return true;
}

String NorviClass::appendDropped(const String& jsonObject, unsigned long dropped) const {
  String normalized = jsonObject;
  normalized.trim();
  const int closing = normalized.lastIndexOf('}');
  if (closing < 0) return String();
  String result = normalized.substring(0, closing);
  if (result.length() > 1) result += ',';
  result += "\"_dropped\":";
  result += String(dropped);
  result += '}';
  return result;
}

bool NorviClass::publishLine(const String& line) {
  if (line.length() > MAX_LINE_BYTES) return false;
  port_->print(line);
  return true;
}

bool NorviClass::publishNamed(const char* name, const String& serializedValue) {
  if (!validateFieldName(name)) return false;
  String line;
  if (dropped_ > 0) {
    String json = "{";
    json += escapeJsonString(name);
    json += ':';
    json += serializedValue;
    json += '}';
    line = "NI:JSON=" + appendDropped(json, dropped_) + '\n';
  } else line = "NI:" + String(name) + '=' + serializedValue + '\n';
  if (line.length() > MAX_LINE_BYTES || !allowPublish()) return false;
  if (!publishLine(line)) return false;
  dropped_ = 0;
  return true;
}

bool NorviClass::validateJsonObject(const String& jsonObject) const {
  const char* cursor = jsonObject.c_str();
  skipWhitespace(cursor);
  if (*cursor++ != '{') return false;
  skipWhitespace(cursor);
  if (*cursor == '}') { ++cursor; skipWhitespace(cursor); return *cursor == '\0'; }
  while (*cursor) {
    const char* keyStart = cursor;
    if (!consumeJsonString(cursor)) return false;
    String key;
    const char* keyCursor = keyStart + 1;
    while (*keyCursor && *keyCursor != '"') { if (*keyCursor == '\\') ++keyCursor; key += *keyCursor++; }
    if (!validateFieldName(key.c_str())) return false;
    skipWhitespace(cursor);
    if (*cursor++ != ':') return false;
    skipWhitespace(cursor);
    if (!consumeJsonValue(cursor)) return false;
    skipWhitespace(cursor);
    if (*cursor == '}') { ++cursor; skipWhitespace(cursor); return *cursor == '\0'; }
    if (*cursor++ != ',') return false;
    skipWhitespace(cursor);
  }
  return false;
}

bool NorviClass::publishJsonObject(const String& jsonObject) {
  String normalized = jsonObject;
  normalized.trim();
  if (!validateJsonObject(normalized)) return false;
  String payload = dropped_ > 0 ? appendDropped(normalized, dropped_) : normalized;
  if (payload.length() == 0) return false;
  String line = "NI:JSON=" + payload + '\n';
  if (line.length() > MAX_LINE_BYTES || !allowPublish()) return false;
  if (!publishLine(line)) return false;
  dropped_ = 0;
  return true;
}

bool NorviClass::publish(const char* name, int value) { return publishNamed(name, String(value)); }
bool NorviClass::publish(const char* name, float value) { return publishNamed(name, String(value, 6)); }
bool NorviClass::publish(const char* name, bool value) { return publishNamed(name, value ? "true" : "false"); }
bool NorviClass::publish(const char* name, const String& value) { return publishNamed(name, escapeJsonString(value.c_str())); }
bool NorviClass::publish(const String& jsonObject) { return publishJsonObject(jsonObject); }

bool NorviClass::validateProtocolName(const char* name, size_t maximum) const {
  if (!name || !name[0]) return false;
  size_t length = 0;
  while (name[length]) {
    const char value = name[length++];
    if (length > maximum) return false;
    if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') || value == '_')) return false;
  }
  return true;
}

bool NorviClass::validateUnit(const char* unit) const {
  if (!unit || !unit[0]) return false;
  size_t length = 0;
  while (unit[length]) {
    const char value = unit[length++];
    if (length > 16 || static_cast<unsigned char>(value) < 0x20 || static_cast<unsigned char>(value) > 0x7e || value == '"' || value == '\\') return false;
  }
  return true;
}

String NorviClass::numberFor(float value) const { return String(value, 6); }

bool NorviClass::publishUnitValue(const char* name, const String& serializedValue, const char* unit) {
  if (!validateFieldName(name) || !validateUnit(unit)) return false;
  String names[1] = {String(name)};
  String values[1] = {serializedValue};
  String units[1] = {String(unit)};
  return sendBatch(names, values, units, 1);
}

bool NorviClass::sendBatch(const String* names, const String* values, const String* units, size_t count, bool* sentItems) {
  if (!count) return false;
  if (sentItems) for (size_t index = 0; index < count; ++index) sentItems[index] = false;

  String object = "{";
  String unitObject = "{";
  bool hasUnits = false;
  bool sentAny = false;
  bool droppedAttached = false;
  size_t chunkStart = 0;

  auto flush = [&](size_t chunkEnd) -> bool {
    if (object.length() <= 1) return true;
    String payload = object;
    if (hasUnits) { payload += ",\"_u\":"; payload += unitObject; payload += "}}"; }
    else payload += '}';
    if (!droppedAttached && dropped_ > 0) { payload = appendDropped(payload, dropped_); droppedAttached = true; }
    const size_t lineBytes = 8 + payload.length() + 1;
    if (lineBytes > MAX_LINE_BYTES || !allowPublish() || !publishLine("NI:JSON=" + payload + '\n')) return false;
    if (sentItems) for (size_t index = chunkStart; index < chunkEnd; ++index) sentItems[index] = true;
    sentAny = true;
    if (droppedAttached) dropped_ = 0;
    object = "{";
    unitObject = "{";
    hasUnits = false;
    chunkStart = chunkEnd;
    return true;
  };

  for (size_t index = 0; index < count; ++index) {
    String item = escapeJsonString(names[index].c_str());
    item += ':';
    item += values[index];
    String nextObject = object;
    if (nextObject.length() > 1) nextObject += ',';
    nextObject += item;

    const bool itemHasUnit = units && units[index].length();
    String nextUnits = unitObject;
    if (itemHasUnit) {
      if (nextUnits.length() > 1) nextUnits += ',';
      nextUnits += escapeJsonString(names[index].c_str());
      nextUnits += ':';
      nextUnits += escapeJsonString(units[index].c_str());
    }

    String candidate = nextObject;
    if (itemHasUnit || hasUnits) {
      candidate += ",\"_u\":";
      candidate += itemHasUnit ? nextUnits : unitObject;
      candidate += "}}";
    } else candidate += '}';

    const size_t reservedBytes = dropped_ > 0 ? 24 : 0;
    if (candidate.length() + 9 + reservedBytes > MAX_LINE_BYTES && object.length() > 1) {
      if (!flush(index)) return sentAny;
      nextObject = "{";
      nextObject += item;
      nextUnits = "{";
      candidate = nextObject;
      if (itemHasUnit) {
        candidate += ",\"_u\":{";
        candidate += escapeJsonString(names[index].c_str());
        candidate += ':';
        candidate += escapeJsonString(units[index].c_str());
        candidate += "}}";
      } else candidate += '}';
    }
    if (candidate.length() + 9 + reservedBytes > MAX_LINE_BYTES) return sentAny;
    object = nextObject;
    if (itemHasUnit) { unitObject = nextUnits; hasUnits = true; }
  }

  if (!flush(count)) return sentAny;
  return sentAny;
}

bool NorviClass::publish(const char* name, long value) { return publishNamed(name, String(value)); }
bool NorviClass::publish(const char* name, unsigned value) { return publishNamed(name, String(static_cast<unsigned long>(value))); }
bool NorviClass::publish(const char* name, unsigned long value) { return publishNamed(name, String(value)); }
bool NorviClass::publish(const char* name, float value, const char* unit) { return publishUnitValue(name, numberFor(value), unit); }
bool NorviClass::publish(const char* name, double value) { return publishNamed(name, numberFor(static_cast<float>(value))); }
bool NorviClass::publish(const char* name, double value, const char* unit) { return publishUnitValue(name, numberFor(static_cast<float>(value)), unit); }
bool NorviClass::publish(const char* name, int value, const char* unit) { return publishUnitValue(name, String(value), unit); }
bool NorviClass::publish(const char* name, long value, const char* unit) { return publishUnitValue(name, String(value), unit); }
bool NorviClass::publish(const char* name, unsigned value, const char* unit) { return publishUnitValue(name, String(static_cast<unsigned long>(value)), unit); }
bool NorviClass::publish(const char* name, unsigned long value, const char* unit) { return publishUnitValue(name, String(value), unit); }

bool NorviClass::watch(const char* name, int& value, uint32_t every, float delta, const char* unit) { return watch(name, static_cast<void*>(&value), VALUE_INT, every, delta, unit); }
bool NorviClass::watch(const char* name, float& value, uint32_t every, float delta, const char* unit) { return watch(name, static_cast<void*>(&value), VALUE_FLOAT, every, delta, unit); }
bool NorviClass::watch(const char* name, bool& value, uint32_t every, float delta, const char* unit) { return watch(name, static_cast<void*>(&value), VALUE_BOOL, every, delta, unit); }
bool NorviClass::watch(const char* name, void* value, ValueType type, uint32_t every, float delta, const char* unit) {
  if (!validateFieldName(name) || (unit && !validateUnit(unit))) return false;
  for (size_t index = 0; index < MAX_WATCHES; ++index) if (!watches_[index].used) {
    const float current = type == VALUE_INT ? static_cast<float>(*static_cast<int*>(value)) : type == VALUE_FLOAT ? *static_cast<float*>(value) : *static_cast<bool*>(value) ? 1.0f : 0.0f;
    watches_[index] = {true, true, String(name), value, type, every < 5 ? 5 : every, delta, current, 0, unit ? String(unit) : String()};
    return true;
  }
  return false;
}

bool NorviClass::alert(const char* key, const char* message, NorviAlertLevel level) {
  if (!validateProtocolName(key, 32) || !message || level < NORVI_INFO || level > NORVI_CRITICAL) return false;
  const size_t length = std::strlen(message);
  if (!length || length > 120) return false;
  String safe;
  for (size_t index = 0; index < length; ++index) {
    const unsigned char value = message[index];
    if (value < 0x20 || value > 0x7e) return false;
    safe += message[index] == '"' ? '\'' : message[index] == '\\' ? '/' : message[index];
  }
  const uint32_t now = millis();
  size_t active = 0;
  for (const AlertRecord& record : alerts_) if (record.used && now - record.at < 60000) {
    ++active;
    if (record.key == key) return false;
  }
  if (active >= MAX_ALERTS_PER_MINUTE) return false;
  String line = "NA:{\"k\":";
  line += escapeJsonString(key);
  line += ",\"m\":";
  line += escapeJsonString(safe.c_str());
  line += ",\"l\":";
  line += String(static_cast<int>(level));
  line += "}\n";
  if (line.length() > 512 || !publishLine(line)) return false;
  alerts_[alertCount_++ % MAX_ALERTS_PER_MINUTE] = {true, String(key), now};
  return true;
}

bool NorviClass::onCommand(const char* name, CommandHandler handler) {
  if (!validateProtocolName(name, 32) || !handler) return false;
  for (Command& command : commands_) if (!command.used) { command = {true, String(name), handler}; return true; }
  return false;
}
bool NorviClass::registerStringSetting(const char* name, StringSettingHandler handler) {
  if (!validateProtocolName(name, 32) || !handler) return false;
  for (Setting& setting : settings_) if (!setting.used) { setting.used = true; setting.name = name; setting.type = SETTING_STRING; setting.stringHandler = handler; return true; }
  return false;
}
bool NorviClass::registerFloatSetting(const char* name, FloatSettingHandler handler) {
  if (!validateProtocolName(name, 32) || !handler) return false;
  for (Setting& setting : settings_) if (!setting.used) { setting.used = true; setting.name = name; setting.type = SETTING_FLOAT; setting.floatHandler = handler; return true; }
  return false;
}
bool NorviClass::registerIntSetting(const char* name, IntSettingHandler handler) {
  if (!validateProtocolName(name, 32) || !handler) return false;
  for (Setting& setting : settings_) if (!setting.used) { setting.used = true; setting.name = name; setting.type = SETTING_INT; setting.intHandler = handler; return true; }
  return false;
}
bool NorviClass::registerBoolSetting(const char* name, BoolSettingHandler handler) {
  if (!validateProtocolName(name, 32) || !handler) return false;
  for (Setting& setting : settings_) if (!setting.used) { setting.used = true; setting.name = name; setting.type = SETTING_BOOL; setting.boolHandler = handler; return true; }
  return false;
}
String NorviClass::setting(const char* name, const char* fallback) { for (const Setting& item : settings_) if (item.used && item.name == name && item.value.length()) return item.value; return String(fallback); }
float NorviClass::settingFloat(const char* name, float fallback) { const String value = setting(name, ""); return value.length() ? value.toFloat() : fallback; }
void NorviClass::setResultMessage(const char* message) {
  resultMessage_ = String();
  for (size_t index = 0; message && message[index] && resultMessage_.length() < 120; ++index) {
    const unsigned char value = message[index];
    if (value < 0x20 || value > 0x7e) continue;
    resultMessage_ += message[index] == '"' ? '\'' : message[index] == '\\' ? '/' : message[index];
  }
}
void NorviClass::begin(unsigned long baud) { Serial.begin(baud); port_ = &Serial; }
void NorviClass::begin(Stream& port) { port_ = &port; }

bool NorviClass::jsonString(const char* json, const char* key, String& value) const {
  String marker = "\"";
  marker += key;
  marker += "\":\"";
  const char* cursor = std::strstr(json, marker.c_str());
  if (!cursor) return false;
  cursor += marker.length();
  while (*cursor && *cursor != '"') {
    const unsigned char current = *cursor++;
    if (current == '\\') {
      const char escaped = *cursor++;
      if (escaped != '"' && escaped != '\\') return false;
      value += escaped;
    } else {
      if (current < 0x20 || current > 0x7e) return false;
      value += static_cast<char>(current);
    }
  }
  return *cursor == '"';
}
bool NorviClass::isDuplicateCommandId(const String& id) { for (const String& old : commandIds_) if (old == id) return true; commandIds_[nextCommandId_++ % MAX_REMEMBERED_IDS] = id; return false; }
void NorviClass::sendCommandResult(const String& id, int result) {
  if (resultMessage_.length() == 0) resultMessage_ = result == 0 ? "ok" : "error";
  String line = "NR:{\"id\":";
  line += escapeJsonString(id.c_str());
  line += ",\"rc\":";
  line += String(result);
  line += ",\"m\":";
  line += escapeJsonString(resultMessage_.c_str());
  line += "}\n";
  if (line.length() <= 512) port_->print(line);
  resultMessage_ = String();
}
void NorviClass::processCommand(const char* json) {
  String id;
  String name;
  String argument;
  if (!jsonString(json, "id", id) || id.length() == 0 || id.length() > 16 || !jsonString(json, "n", name) || !jsonString(json, "a", argument) || argument.length() > 256 || isDuplicateCommandId(id)) return;
  bool found = false;
  int result = 0;
  for (const Command& command : commands_) if (command.used && command.name == name) { found = true; result = command.handler(argument); break; }
  if (!found) { result = -404; resultMessage_ = "unknown command"; }
  sendCommandResult(id, result);
}
void NorviClass::processSetting(const char* json) {
  String name;
  String value;
  if (!jsonString(json, "n", name) || !jsonString(json, "v", value) || value.length() > 128) return;
  for (Setting& item : settings_) if (item.used && item.name == name) {
    item.value = value;
    if (item.type == SETTING_STRING) item.stringHandler(value);
    else if (item.type == SETTING_FLOAT) item.floatHandler(value.toFloat());
    else if (item.type == SETTING_INT) item.intHandler(static_cast<int>(std::strtol(value.c_str(), nullptr, 10)));
    else item.boolHandler(value == "true" || value == "1");
    return;
  }
}
void NorviClass::processResponse(const char* response) {
  if (std::strncmp(response, "hello=", 6) == 0) { helloAnswered_ = true; }
  else if (std::strncmp(response, "time=", 5) == 0) { timeValue_ = static_cast<uint32_t>(std::strtoul(response + 5, nullptr, 10)); timeAtMs_ = millis(); timeIsValid_ = timeValue_ != 0; }
  else if (std::strncmp(response, "conn=", 5) == 0) { connectedValue_ = response[5] == '1'; connectedKnown_ = true; connectedAtMs_ = millis(); }
  else if (std::strncmp(response, "id=", 3) == 0) { deviceIdValue_ = String(response + 3); deviceIdAnswered_ = true; }
}
void NorviClass::processLine(const char* line) { if (std::strncmp(line, "NC:", 3) == 0) processCommand(line + 3); else if (std::strncmp(line, "NT:", 3) == 0) processSetting(line + 3); else if (std::strncmp(line, "NQR:", 4) == 0) processResponse(line + 4); }

void NorviClass::runWatches(uint32_t now) {
  String names[MAX_WATCHES];
  String values[MAX_WATCHES];
  String units[MAX_WATCHES];
  size_t watchIndexes[MAX_WATCHES];
  bool sentItems[MAX_WATCHES];
  size_t count = 0;
  for (size_t index = 0; index < MAX_WATCHES; ++index) if (watches_[index].used) {
    Watch& watch = watches_[index];
    const float current = watch.type == VALUE_INT ? static_cast<float>(*static_cast<int*>(watch.value)) : watch.type == VALUE_FLOAT ? *static_cast<float*>(watch.value) : *static_cast<bool*>(watch.value) ? 1.0f : 0.0f;
    const bool due = watch.first || now - watch.sentAt >= watch.every * 1000UL || (watch.delta > 0 && std::fabs(current - watch.last) >= watch.delta);
    if (due) {
      watchIndexes[count] = index;
      names[count] = watch.name;
      values[count] = watch.type == VALUE_INT ? String(*static_cast<int*>(watch.value)) : watch.type == VALUE_FLOAT ? numberFor(current) : (current > 0 ? "true" : "false");
      units[count] = watch.unit;
      ++count;
    }
  }
  if (!count) return;
  sendBatch(names, values, units, count, sentItems);
  for (size_t index = 0; index < count; ++index) if (sentItems[index]) {
    Watch& watch = watches_[watchIndexes[index]];
    watch.first = false;
    watch.last = watch.type == VALUE_INT ? static_cast<float>(*static_cast<int*>(watch.value)) : watch.type == VALUE_FLOAT ? *static_cast<float*>(watch.value) : *static_cast<bool*>(watch.value) ? 1.0f : 0.0f;
    watch.sentAt = now;
  }
}

void NorviClass::request(const char* query, uint32_t& lastRequest, uint32_t interval) {
  const uint32_t now = millis();
  if (lastRequest == UINT32_MAX || now - lastRequest >= interval) { String line = "NQ:"; line += query; line += '\n'; port_->print(line); lastRequest = now; }
}
void NorviClass::loop() {
  const uint32_t now = millis();
  if (!helloSent_ || (!helloAnswered_ && now - helloAt_ >= 10000)) { port_->print("NQ:hello\n"); helloSent_ = true; helloAt_ = now; }
  while (port_->available() > 0) {
    const int incoming = port_->read();
    if (incoming < 0) break;
    const char value = static_cast<char>(incoming);
    if (value == '\n') {
      if (!inputTooLong_) {
        if (inputLength_ > 0 && input_[inputLength_ - 1] == '\r') --inputLength_;
        input_[inputLength_] = '\0';
        processLine(input_);
      }
      inputLength_ = 0;
      inputTooLong_ = false;
    } else if (!inputTooLong_) {
      if (inputLength_ < MAX_INCOMING_BYTES) input_[inputLength_++] = value;
      else inputTooLong_ = true;
    }
  }
  runWatches(now);
}
uint32_t NorviClass::time() { request("time", timeRequestAtMs_, timeIsValid_ ? 300000 : 30000); return timeIsValid_ ? timeValue_ + (millis() - timeAtMs_) / 1000 : 0; }
bool NorviClass::timeValid() { return timeIsValid_; }
bool NorviClass::connected() { request("conn", connectedRequestAtMs_, 5000); return connectedKnown_ && connectedValue_; }
String NorviClass::deviceId() { if (!deviceIdAnswered_) request("id", deviceIdRequestAtMs_, 30000); return deviceIdValue_; }
