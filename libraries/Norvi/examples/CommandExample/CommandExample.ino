#include <Norvi.h>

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
