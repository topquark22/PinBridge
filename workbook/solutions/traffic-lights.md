---
title: "Reference solution: Traffic light simulator"
permalink: /workbook/solutions/traffic-lights/
section: workbook
---

[Back to the exercise]({{ '/workbook/traffic-lights/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

This solution uses an explicit phase machine and local timing; the host's configuration is applied at the next green entry. All LEDs are cleared before a new phase is displayed, preventing conflicting outputs even during successive digitalWrite calls.

The TrafficDemo 1.0.0 states are green=0, amber=1, walk=2 and all-red=3. Requests accepted during an already scheduled crossing cause the next crossing. The model does not implement real-world traffic-signal requirements. To exercise a mid-cycle setting change without reopening serial, use bridge.rpc.setGreen(ms=10000) and bridge.rpc.trafficStatus() in one interactive PinBridge session with the specified application identity.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>
#include <GPIOUtils.h>

constexpr uint8_t RED = 3, AMBER = 4, GREEN = 5, WALK = 6;
Debounce button(2, INPUT_PULLUP, 25);
PinBridge bridge;
enum Phase : uint8_t { Green, Amber, Walk, AllRed };
Phase phase = Green;
uint32_t configuredMs = 5000, activeMs = 5000, enteredAt = 0;
bool pending = false, ready = false;

void enterPhase(Phase next, uint32_t now) {
  digitalWrite(RED, LOW);
  digitalWrite(AMBER, LOW);
  digitalWrite(GREEN, LOW);
  digitalWrite(WALK, LOW);
  phase = next;
  enteredAt = now;
  if (next == Green) {
    activeMs = configuredMs;
    digitalWrite(GREEN, HIGH);
  } else if (next == Amber) {
    pending = false;
    digitalWrite(AMBER, HIGH);
  } else {
    digitalWrite(RED, HIGH);
    if (next == Walk) digitalWrite(WALK, HIGH);
  }
}

ServiceStatus setGreen(const ServiceRequest& request,
                       ServiceReply&, void*) {
  uint64_t value;
  if (request.fieldCount() != 1 || !request.getUInt("ms", value)
      || value < 3000 || value > 15000) {
    return ServiceStatus::serviceError(256);
  }
  configuredMs = static_cast<uint32_t>(value);
  return ServiceStatus::ok();
}

ServiceStatus trafficStatus(const ServiceRequest& request,
                            ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("phase", phase) || !reply.putBool("pending", pending)
      || !reply.putUInt("green_ms", configuredMs)
      || !reply.putUInt("active_ms", activeMs)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor setMethod = {"setGreen", ServiceWrite};
static const MethodDescriptor statusMethod = {"trafficStatus", ServiceRead};

void setup() {
  button.begin();
  pinMode(RED, OUTPUT);
  pinMode(AMBER, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(WALK, OUTPUT);
  enterPhase(Green, millis());
  ready = bridge.setApplicationInfo("TrafficDemo", "1.0.0")
       && bridge.registerMethod(setMethod, setGreen)
       && bridge.registerMethod(statusMethod, trafficStatus)
       && bridge.begin();
}

void loop() {
  button.read();
  if (button.fell()) pending = true;
  uint32_t now = millis();
  uint32_t elapsed = now - enteredAt;
  if (phase == Green && pending && elapsed >= activeMs) {
    enterPhase(Amber, now);
  } else if (phase == Amber && elapsed >= 2000) {
    enterPhase(Walk, now);
  } else if (phase == Walk && elapsed >= 5000) {
    enterPhase(AllRed, now);
  } else if (phase == AllRed && elapsed >= 1000) {
    enterPhase(Green, now);
  }
  if (ready) bridge.update();
}
```

## Python program

Save this as `traffic_lights.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
import argparse
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"
parser = argparse.ArgumentParser()
parser.add_argument("--green-ms", type=int)
args = parser.parse_args()

with PinBridge(port=PORT, expected_app="TrafficDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    if args.green_ms is not None:
        rpc.setGreen(ms=args.green_ms)
    try:
        previous = None
        while True:
            status = rpc.trafficStatus()
            if status != previous:
                names = ("green", "amber", "walk", "all-red")
                print(names[status["phase"]], status)
                previous = status
            sleep(0.1)
    except KeyboardInterrupt:
        pass
```

```sh
python traffic_lights.py
```

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
