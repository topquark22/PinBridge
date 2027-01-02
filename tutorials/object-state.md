---
title: "4. Wrap a C++ object"
permalink: /tutorials/object-state/
section: tutorials
---

The first tutorial called a stateless function. Here the host interacts with a living C++ object whose state belongs to the sketch. The host sees a small, intentional interface rather than the object's internal representation.

## Objectives and equipment

- Expose application state through a getter and validated setter.
- Associate multiple methods with one persistent instance using the registration context.
- Show that rejecting an invalid request leaves this particular object unchanged.

Use a Nano with USB data cable and the installed libraries. There is no external wiring. The sketch creates a Controller holding a threshold in the range 0–1023. That range is an application decision, not a constraint imposed by RPC.

| Method | Operation | Arguments | Result |
|---|---|---|---|
| getThreshold | READ | None | value |
| setThreshold | WRITE | value: integer 0–1023 | Empty map |

## Arduino sketch

Create the sketch `object_state` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
#include <PinBridge.h>

class Controller {
public:
  void setThreshold(uint16_t value) {
    threshold_ = value;
  }

  uint16_t threshold() const {
    return threshold_;
  }

private:
  uint16_t threshold_ = 0;
};

PinBridge bridge;
Controller controller;
bool ready = false;

ServiceStatus setThreshold(const ServiceRequest& request,
                           ServiceReply&, void* context) {
  uint64_t value;
  if (request.fieldCount() != 1 || !request.getUInt("value", value)
      || value > 1023) {
    return ServiceStatus::serviceError(256);
  }
  static_cast<Controller*>(context)->setThreshold(static_cast<uint16_t>(value));
  return ServiceStatus::ok();
}

ServiceStatus getThreshold(const ServiceRequest& request,
                           ServiceReply& reply, void* context) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("value", static_cast<Controller*>(context)->threshold())) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor setThresholdMethod = {"setThreshold", ServiceWrite};
static const MethodDescriptor getThresholdMethod = {"getThreshold", ServiceRead};

void setup() {
  ready = bridge.setApplicationInfo("ThresholdDemo", "1.0.0")
       && bridge.registerMethod(setThresholdMethod, setThreshold, &controller)
       && bridge.registerMethod(getThresholdMethod, getThreshold, &controller)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

## Python program

Save this as `object_state.py`, set `PORT` to your Nano's port (for example `"COM6"`), and run it in the virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from pypinbridge import PinBridge, ServiceError

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    initial = rpc.getThreshold()["value"]
    print("Initial:", initial)
    print("Setter result:", rpc.setThreshold(value=512))
    assert rpc.getThreshold()["value"] == 512

    try:
        rpc.setThreshold(value=1024)
    except ServiceError as exc:
        if (exc.group, exc.code) != (66, 256):
            raise
        print("Out-of-range value rejected")
    else:
        raise AssertionError("Expected the setter to reject 1024")

    print("Current:", rpc.getThreshold()["value"])
    assert rpc.getThreshold()["value"] == 512
```

```sh
python object_state.py
```

## Observe the result

After uploading or resetting the board, expect:

```text
Initial: 0
Setter result: {}
Out-of-range value rejected
Current: 512
```

A subsequent connection without a board reset may see the previous threshold. The program explicitly assigns 512, so its assertions still apply.

## How it works

Each MethodDescriptor has a name and declares READ or WRITE. Both handlers receive the same pointer to the global Controller, which they cast to Controller*. The descriptor and object must outlive their registration. The handler validates the incoming map before invoking the setter. It returns group 66 code 256 for an invalid value; that code belongs to this application and does not mean the same thing in every protocol group.

The successful setter returns an empty map; the getter reads the actual device-side object and returns a map with a value field. Neither caller needs to know the memory layout of the object. Closing Python does not itself destroy the object. A hardware reset does reinitialize it; this example has no EEPROM persistence.

## Experiments

- Set 0 and 1023, then confirm the values with the getter.
- Try a negative value or an unexpected argument name on this bench sketch.
- Add another Controller instance and a second pair of method names referring to it. Verify that the two objects retain independent state.

See [Named methods]({{ '/manual/methods/' | relative_url }}) and [RPC]({{ '/manual/rpc/' | relative_url }}).
