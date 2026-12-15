#include <Norvi.h>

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
