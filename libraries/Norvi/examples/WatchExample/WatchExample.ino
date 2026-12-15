#include <Norvi.h>

int motorSpeed = 0;
float temperature = 23.5f;

void setup() {
  Norvi.begin(115200);
  Norvi.watch("motor_speed", motorSpeed, 5);
  Norvi.watch("temperature", temperature, 10, 0.5f, "C");
}

void loop() {
  Norvi.loop();
  motorSpeed++;
  delay(1000);
}
