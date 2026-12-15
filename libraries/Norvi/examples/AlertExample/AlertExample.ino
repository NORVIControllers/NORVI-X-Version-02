#include <Norvi.h>

void setup() {
  Norvi.begin(115200);
  Norvi.alert("boot", "Main CPU started", NORVI_INFO);
}

void loop() {
  Norvi.loop();
}
