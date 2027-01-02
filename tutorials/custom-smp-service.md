---
title: "9. Define a custom SMP service"
permalink: /tutorials/custom-smp-service/
section: tutorials
---

Named methods are convenient for individual application operations. A custom SMP service groups multiple related commands into a separately identified, versioned contract. We will implement a small counter service without using the named-method registry.

## Objectives and equipment

Use a classic Nano with USB cable and the installed libraries. No external wiring is needed.

The service has group 256, name org.example.counter, major version 1 and minor version 0. In a larger system coordinate custom group assignments; group IDs must be unique on a controller.

| Command ID | Operation | Request fields | Success fields |
|---|---|---|---|
| 0 | READ | None | value: integer 0–65535 |
| 1 | WRITE | value: integer 0–65535 | None |

Group 256 service error 1 means a supplied unsigned value exceeds the permitted maximum. A malformed request returns a management error.

## Arduino sketch

Create the sketch `custom_smp_service` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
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
```

## Python program

Save this as `custom_smp_service.py`, set `PORT` to the actual serial port, and run it using your installed Python environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from pypinbridge import PinBridge, ServiceError

PORT = "/dev/ttyUSB0"


class Counter:
    def __init__(self, service):
        self._service = service

    def value(self):
        return self._service.read(0)["value"]

    def set_value(self, value):
        self._service.write(1, {"value": value})


with PinBridge(port=PORT, expected_app="CounterDemo",
               expected_appver="1.0.0") as bridge:
    service = bridge.service("org.example.counter", major=1, minor=0)
    print(service.info)
    counter = Counter(service)
    print("Before:", counter.value())
    counter.set_value(42)
    assert counter.value() == 42
    try:
        counter.set_value(65536)
    except ServiceError as exc:
        if (exc.group, exc.code) != (service.info.group, 1):
            raise
        print("Invalid value rejected")
    else:
        raise AssertionError("Expected range validation")
    print("After:", counter.value())
    assert counter.value() == 42
```

```sh
python custom_smp_service.py
```

## Observe the result

Following an upload/reset, the initial value is zero. The service information describes the discovered group and version. The valid write sets the counter to 42; the invalid write is rejected and the following read returns 42. The initial value may differ if the board was not reset between sessions.

## How it works

The static command table declares command IDs and supported operations; the static ServiceDescriptor describes the group and version. The handler receives the command ID and context pointer and dispatches the operation. It checks request fields and values before performing the mutation and checks whether reply encoding succeeded.

The host finds the service by name and exact major number, and requests a minimum minor version. It does not assume which numeric group was assigned. The Counter class wraps the session-bound Service object and translates descriptive methods into numeric commands. It could be reused in multiple applications that implement the same contract.

READ and WRITE are protocol operations. This service has only two commands and deliberately uses flat integer maps that fit the fixed packet buffers. A more complex schema must be documented and budgeted carefully.

## Experiments

- Read/write 0 and 65535; check each readback.
- Try looking up major version 2 or minimum minor version 1; the required contract is unavailable.
- Add a side-effect-free query for the maximum allowed value with a new command ID; document a compatible minor revision and update the client.

See [Custom services]({{ '/manual/custom-services/' | relative_url }}) for registration, versioning, supported types and packet limits.
