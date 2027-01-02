#include <GPIOUtils.h>
#include <PinBridge.h>

Debounce button(2, INPUT_PULLUP, 25);
PinBridge bridge;
bool ready = false;

static const ResourceDescriptor buttonResource =
  ResourceBuilder("button")
    .read([](void*, bool& value) -> ResourceStatus {
      value = button.stable();
      return ResourceStatus::Ok;
    })
    .build();

static const ResourceDescriptor ledResource =
  ResourceBuilder("led")
    .write([](void*, bool value) -> ResourceStatus {
      digitalWrite(LED_BUILTIN, value);
      return ResourceStatus::Ok;
    })
    .build();

void setup() {
  button.begin();
  pinMode(LED_BUILTIN, OUTPUT);

  ready = bridge.setApplicationInfo("BasicGPIO", "1.0.0")
       && bridge.registerResource(buttonResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  button.read();
  if (ready) {
    bridge.update();
  }
}
