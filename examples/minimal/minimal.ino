#include <PinBridge.h>

#if defined(ARDUINO_ARCH_ESP8266)
static constexpr uint8_t SwitchPin = 4; // NodeMCU D2, not boot strap GPIO2.
static constexpr uint8_t LedOn = LOW;
static constexpr uint8_t LedOff = HIGH;
#else
static constexpr uint8_t SwitchPin = 2;
static constexpr uint8_t LedOn = HIGH;
static constexpr uint8_t LedOff = LOW;
#endif

PinBridge bridge;
bool ready = false;

ResourceStatus readSwitch(void*, bool& value) {
  value = digitalRead(SwitchPin) == HIGH;
  return ResourceStatus::Ok;
}

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? LedOn : LedOff);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor switchResource = {
  "switch", 0, nullptr, readSwitch, nullptr, nullptr, nullptr, nullptr
};

static const ResourceDescriptor ledResource = {
  "led", 0, nullptr, nullptr, writeLed, nullptr, nullptr, nullptr
};

void setup() {
  pinMode(SwitchPin, INPUT_PULLUP);
#if defined(ARDUINO_ARCH_ESP8266)
  digitalWrite(LED_BUILTIN, LedOff);
  pinMode(LED_BUILTIN, OUTPUT);
#else
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LedOff);
#endif

  ready = bridge.setApplicationInfo("Minimal", "1.0.0")
       && bridge.registerResource(switchResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
