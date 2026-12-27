#include <GPIOUtils.h>
#include <PinBridge.h>

Debounce button(2, INPUT_PULLUP, 25);
PinBridge bridge;

void setup() {
  button.begin();

  bridge.registerDigitalInput("button", []() {
    return button.stable();
  });

  pinMode(LED_BUILTIN, OUTPUT);

  bridge.registerDigitalOutput("led", [](bool value) {
    digitalWrite(LED_BUILTIN, value);
  });

  bridge.begin();
}

void loop() {
  button.read();
  bridge.update();
}
