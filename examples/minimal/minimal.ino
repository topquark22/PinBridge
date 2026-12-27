#include <PinBridge.h>

PinBridge bridge;

void setup() {
  bridge.begin(115200);
}

void loop() {
  bridge.update();
}