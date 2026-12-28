#include <PinBridge.h>

struct PinState {
  bool configured;
  ResourceMode mode;
};

const uint8_t IO_PIN = 4;
PinBridge bridge;
PinState state = {false, ResourceMode::Input};
bool ready = false;

ResourceStatus configurePin(void* context, ResourceMode mode, bool initial) {
  PinState& pin = *static_cast<PinState*>(context);
  switch (mode) {
    case ResourceMode::Input:
      pinMode(IO_PIN, INPUT);
      break;
    case ResourceMode::InputPullUp:
      pinMode(IO_PIN, INPUT_PULLUP);
      break;
    case ResourceMode::Output:
      digitalWrite(IO_PIN, initial ? HIGH : LOW);
      pinMode(IO_PIN, OUTPUT);
      break;
    default:
      return ResourceStatus::BadMode;
  }
  pin.mode = mode;
  pin.configured = true;
  return ResourceStatus::Ok;
}

ResourceStatus readPin(void* context, bool& value) {
  PinState& pin = *static_cast<PinState*>(context);
  if (!pin.configured) {
    return ResourceStatus::NotConfigured;
  }
  value = digitalRead(IO_PIN) == HIGH;
  return ResourceStatus::Ok;
}

ResourceStatus writePin(void* context, bool value) {
  PinState& pin = *static_cast<PinState*>(context);
  if (!pin.configured) {
    return ResourceStatus::NotConfigured;
  }
  if (pin.mode != ResourceMode::Output) {
    return ResourceStatus::WrongMode;
  }
  digitalWrite(IO_PIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

ResourceStatus releasePin(void* context) {
  PinState& pin = *static_cast<PinState*>(context);
  pinMode(IO_PIN, INPUT);
  digitalWrite(IO_PIN, LOW);
  pin.mode = ResourceMode::Input;
  pin.configured = false;
  return ResourceStatus::Ok;
}

static const ResourceDescriptor ioResource =
  ResourceBuilder("io")
    .configure(ResourceModeInput | ResourceModeInputPullUp |
               ResourceModeOutput, configurePin)
    .read(readPin)
    .write(writePin)
    .release(releasePin)
    .build();

void setup() {
  releasePin(&state);
  ready = bridge.setApplicationInfo("ConfigurableGPIO", "1.0.0")
       && bridge.registerResource(ioResource, &state)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
