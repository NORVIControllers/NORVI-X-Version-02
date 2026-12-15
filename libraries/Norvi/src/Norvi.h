#pragma once

#include <Arduino.h>
#include <functional>
#include <stdint.h>
#include <type_traits>

enum NorviAlertLevel { NORVI_INFO = 0, NORVI_WARN = 1, NORVI_CRITICAL = 2 };

class NorviClass;

namespace norvi_detail {
template <typename T>
struct SettingCallableArgument : SettingCallableArgument<decltype(&T::operator())> {};

template <typename Return, typename Argument>
struct SettingCallableArgument<Return (*)(Argument)> { using type = Argument; };

template <typename Return, typename Class, typename Argument>
struct SettingCallableArgument<Return (Class::*)(Argument) const> { using type = Argument; };

template <typename Return, typename Class, typename Argument>
struct SettingCallableArgument<Return (Class::*)(Argument)> { using type = Argument; };

template <typename Type>
using Unqualified = typename std::remove_cv<typename std::remove_reference<Type>::type>::type;

template <typename Type>
struct SettingKind { static constexpr int value = 0; };

template <> struct SettingKind<String> { static constexpr int value = 1; };
template <> struct SettingKind<float> { static constexpr int value = 2; };
template <> struct SettingKind<double> { static constexpr int value = 2; };
template <> struct SettingKind<int> { static constexpr int value = 3; };
template <> struct SettingKind<long> { static constexpr int value = 3; };
template <> struct SettingKind<bool> { static constexpr int value = 4; };

template <int Kind>
struct SettingDispatch;
}

class NorviClass {
public:
  using CommandHandler = std::function<int(const String&)>;
  using StringSettingHandler = std::function<void(const String&)>;
  using FloatSettingHandler = std::function<void(float)>;
  using IntSettingHandler = std::function<void(int)>;
  using BoolSettingHandler = std::function<void(bool)>;

  bool publish(const char* name, int value);
  bool publish(const char* name, long value);
  bool publish(const char* name, unsigned value);
  bool publish(const char* name, unsigned long value);
  bool publish(const char* name, float value);
  bool publish(const char* name, double value);
  bool publish(const char* name, bool value);
  bool publish(const char* name, const String& value);
  bool publish(const String& jsonObject);
  bool publish(const char* name, int value, const char* unit);
  bool publish(const char* name, long value, const char* unit);
  bool publish(const char* name, unsigned value, const char* unit);
  bool publish(const char* name, unsigned long value, const char* unit);
  bool publish(const char* name, float value, const char* unit);
  bool publish(const char* name, double value, const char* unit);

  bool watch(const char* name, int& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr);
  bool watch(const char* name, float& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr);
  bool watch(const char* name, bool& variable, uint32_t everySeconds, float changeDelta = 0, const char* unit = nullptr);
  bool alert(const char* key, const char* message, NorviAlertLevel level);
  bool onCommand(const char* name, CommandHandler handler);
  template <typename F>
  bool onSetting(const char* name, F handler) {
    using Callable = typename std::decay<F>::type;
    using Argument = typename norvi_detail::SettingCallableArgument<Callable>::type;
    using Kind = norvi_detail::SettingKind<typename norvi_detail::Unqualified<Argument>>;
    static_assert(Kind::value != 0, "onSetting handler must take String, float, int or bool");
    return norvi_detail::SettingDispatch<Kind::value>::call(this, name, handler);
  }
  String setting(const char* name, const char* fallback = "");
  float settingFloat(const char* name, float fallback);
  void setResultMessage(const char* message);
  void begin(unsigned long baud);
  void begin(Stream& port = Serial);
  void loop();
  uint32_t time();
  bool timeValid();
  bool connected();
  String deviceId();

private:
  template <int Kind> friend struct norvi_detail::SettingDispatch;
  static constexpr float RATE_PER_SECOND = 10.0f;
  static constexpr float TOKEN_CAPACITY = 10.0f;
  static constexpr size_t MAX_LINE_BYTES = 1024;
  static constexpr size_t MAX_INCOMING_BYTES = 600;
  static constexpr size_t MAX_WATCHES = 8;
  static constexpr size_t MAX_COMMANDS = 8;
  static constexpr size_t MAX_SETTINGS = 16;
  static constexpr size_t MAX_REMEMBERED_IDS = 8;
  static constexpr size_t MAX_ALERTS_PER_MINUTE = 4;

  enum ValueType { VALUE_INT, VALUE_FLOAT, VALUE_BOOL };
  struct Watch { bool used; bool first; String name; void* value; ValueType type; uint32_t every; float delta; float last; uint32_t sentAt; String unit; };
  struct Command { bool used; String name; CommandHandler handler; };
  enum SettingType { SETTING_STRING, SETTING_FLOAT, SETTING_INT, SETTING_BOOL };
  struct Setting { bool used; String name; SettingType type; String value; StringSettingHandler stringHandler; FloatSettingHandler floatHandler; IntSettingHandler intHandler; BoolSettingHandler boolHandler; };
  struct AlertRecord { bool used; String key; uint32_t at; };

  Stream* port_ = &Serial;
  float tokens_ = TOKEN_CAPACITY;
  unsigned long lastRefillMs_ = 0;
  unsigned long dropped_ = 0;
  bool clockInitialized_ = false;
  Watch watches_[MAX_WATCHES]{};
  Command commands_[MAX_COMMANDS]{};
  Setting settings_[MAX_SETTINGS]{};
  AlertRecord alerts_[MAX_ALERTS_PER_MINUTE]{};
  size_t alertCount_ = 0;
  String commandIds_[MAX_REMEMBERED_IDS];
  size_t nextCommandId_ = 0;
  char input_[MAX_INCOMING_BYTES + 1]{};
  size_t inputLength_ = 0;
  bool inputTooLong_ = false;
  bool helloSent_ = false;
  bool helloAnswered_ = false;
  uint32_t helloAt_ = 0;
  uint32_t timeValue_ = 0;
  uint32_t timeAtMs_ = 0;
  uint32_t timeRequestAtMs_ = UINT32_MAX;
  bool timeIsValid_ = false;
  uint32_t connectedAtMs_ = 0;
  uint32_t connectedRequestAtMs_ = UINT32_MAX;
  bool connectedValue_ = false;
  bool connectedKnown_ = false;
  String deviceIdValue_;
  uint32_t deviceIdRequestAtMs_ = UINT32_MAX;
  bool deviceIdAnswered_ = false;
  String resultMessage_;

  bool allowPublish();
  bool publishLine(const String& line);
  bool publishNamed(const char* name, const String& serializedValue);
  bool publishJsonObject(const String& jsonObject);
  bool publishUnitValue(const char* name, const String& serializedValue, const char* unit);
  bool sendBatch(const String* names, const String* values, const String* units, size_t count, bool* sentItems = nullptr);
  bool validateJsonObject(const String& jsonObject) const;
  bool validateFieldName(const char* name) const;
  bool validateProtocolName(const char* name, size_t maximum) const;
  bool validateUnit(const char* unit) const;
  bool registerStringSetting(const char* name, StringSettingHandler handler);
  bool registerFloatSetting(const char* name, FloatSettingHandler handler);
  bool registerIntSetting(const char* name, IntSettingHandler handler);
  bool registerBoolSetting(const char* name, BoolSettingHandler handler);
  bool watch(const char* name, void* value, ValueType type, uint32_t every, float delta, const char* unit);
  String escapeJsonString(const char* value) const;
  String appendDropped(const String& jsonObject, unsigned long dropped) const;
  String numberFor(float value) const;
  void processLine(const char* line);
  void processCommand(const char* json);
  void processSetting(const char* json);
  void processResponse(const char* response);
  bool jsonString(const char* json, const char* key, String& value) const;
  bool isDuplicateCommandId(const String& id);
  void sendCommandResult(const String& id, int result);
  void runWatches(uint32_t now);
  void request(const char* query, uint32_t& lastRequest, uint32_t interval);
};

namespace norvi_detail {
template <> struct SettingDispatch<1> {
  template <typename F> static bool call(NorviClass* norvi, const char* name, F handler) { return norvi->registerStringSetting(name, NorviClass::StringSettingHandler(handler)); }
};
template <> struct SettingDispatch<2> {
  template <typename F> static bool call(NorviClass* norvi, const char* name, F handler) { return norvi->registerFloatSetting(name, NorviClass::FloatSettingHandler(handler)); }
};
template <> struct SettingDispatch<3> {
  template <typename F> static bool call(NorviClass* norvi, const char* name, F handler) { return norvi->registerIntSetting(name, NorviClass::IntSettingHandler(handler)); }
};
template <> struct SettingDispatch<4> {
  template <typename F> static bool call(NorviClass* norvi, const char* name, F handler) { return norvi->registerBoolSetting(name, NorviClass::BoolSettingHandler(handler)); }
};
}

extern NorviClass Norvi;
