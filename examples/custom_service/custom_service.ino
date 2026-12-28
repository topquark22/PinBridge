#include <PinBridge.h>

PinBridge bridge;
uint16_t counter = 0;
bool ready = false;

static const ServiceCommand counterCommands[] = {
  {0, ServiceRead},
  {1, ServiceWrite}
};

static const ServiceDescriptor counterService = {
  256, "org.example.counter", 1, 0, counterCommands, 2
};

ServiceStatus handleCounter(const ServiceRequest& request,
                            ServiceReply& reply, void* context) {
  uint16_t& value = *static_cast<uint16_t*>(context);
  switch (request.command()) {
    case 0:
      if (request.fieldCount() != 0) {
        return ServiceStatus::managementError(3);
      }
      if (!reply.putUInt("value", value)) {
        return ServiceStatus::managementError(7);
      }
      return ServiceStatus::ok();
    case 1: {
      uint64_t next;
      if (request.fieldCount() != 1 || !request.getUInt("value", next)) {
        return ServiceStatus::managementError(3);
      }
      if (next > UINT16_MAX) {
        return ServiceStatus::serviceError(1);
      }
      value = static_cast<uint16_t>(next);
      return ServiceStatus::ok();
    }
    default:
      return ServiceStatus::managementError(8);
  }
}

void setup() {
  ready = bridge.setApplicationInfo("CounterDemo", "1.0.0")
       && bridge.registerService(counterService, handleCounter, &counter)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
