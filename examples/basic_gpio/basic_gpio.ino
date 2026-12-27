#include <GPIOUtils.h>
#include <PinBridge.h>

#if defined(ARDUINO_ARCH_ESP8266)
static constexpr uint8_t ButtonPin = 4; // NodeMCU D2, not boot strap GPIO2.
static constexpr uint8_t LedOn = LOW;
static constexpr uint8_t LedOff = HIGH;
#else
static constexpr uint8_t ButtonPin = 2;
static constexpr uint8_t LedOn = HIGH;
static constexpr uint8_t LedOff = LOW;
#endif

Debounce button(ButtonPin, INPUT_PULLUP, 25);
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
    digitalWrite(LED_BUILTIN, value ? LedOn : LedOff);
    return ResourceStatus::Ok;
  },
  nullptr, nullptr, nullptr
};

void setup() {
  button.begin();
#if defined(ARDUINO_ARCH_ESP8266)
  digitalWrite(LED_BUILTIN, LedOff);
  pinMode(LED_BUILTIN, OUTPUT);
#else
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LedOff);
#endif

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
