#include <GPIOUtils.h>
#include <PinBridge.h>

Debounce button(2, INPUT_PULLUP, 25);
PinBridge bridge;
bool ready = false;

static const ResourceDescriptor buttonResource = {
  "button", 0, nullptr,
  [](void*, bool& value) -> ResourceStatus {
    value = button.stable();
    return ResourceStatus::Ok;
  },
  nullptr, nullptr, nullptr, nullptr
};

static const ResourceDescriptor ledResource = {
  "led", 0, nullptr, nullptr,
  [](void*, bool value) -> ResourceStatus {
    digitalWrite(LED_BUILTIN, value);
    return ResourceStatus::Ok;
  },
  nullptr, nullptr, nullptr
};

void setup() {
  button.begin();
  pinMode(LED_BUILTIN, OUTPUT);

  ready = bridge.registerResource(buttonResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  button.read();
  if (ready) {
    bridge.update();
  }
}
