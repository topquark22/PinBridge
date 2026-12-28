#include <PinBridge.h>

const uint8_t POT_PIN = A0;
const uint8_t LED_PIN = 3;  // PWM-capable pin on the classic Nano
PinBridge bridge;
bool ready = false;

ResourceStatus readPot(void*, uint16_t& value) {
  value = static_cast<uint16_t>(analogRead(POT_PIN));
  return ResourceStatus::Ok;
}

ResourceStatus writeBrightness(void*, uint8_t duty) {
  analogWrite(LED_PIN, duty);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor potResource =
  ResourceBuilder("pot").analogRead(readPot).build();

static const ResourceDescriptor ledResource =
  ResourceBuilder("led").analogWrite(writeBrightness).build();

void setup() {
  pinMode(POT_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  analogWrite(LED_PIN, 0);

  ready = bridge.setApplicationInfo("AnalogGPIO", "1.0.0")
       && bridge.registerResource(potResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
