---
title: "10. Recover from a disconnect or reset"
permalink: /tutorials/session-recovery/
section: tutorials
---

Disconnection and reset are normal events in serial systems. The host must not assume that its cached handles or previous knowledge of device state remain valid. This bench project lets you deliberately interrupt a connection, then re-establish it under operator control.

## Objectives and equipment

Use a classic Nano with USB data cable and the installed libraries. There is no external wiring. The sketch provides the same versioned counter service used in [Tutorial 9]({{ '/tutorials/custom-smp-service/' | relative_url }}); the complete sketch is repeated below.

The Python program sets a harmless marker value once, repeatedly reads it and reports failures. The value lives in volatile Arduino RAM and is initialized to zero after reset.

## Arduino sketch

Create the sketch `session_recovery` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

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

Save this as `session_recovery.py`, set `PORT` to the actual serial port, and run it using your installed Python environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge, PinBridgeError

PORT = "/dev/ttyUSB0"

bridge = PinBridge(port=PORT, expected_app="CounterDemo",
                   expected_appver="1.0.0")
try:
    bridge.connect()
    counter = bridge.service("org.example.counter", major=1)
    counter.write(1, {"value": 42})
    print("Marker:", counter.read(0)["value"])

    while True:
        try:
            print("Current:", counter.read(0)["value"])
            sleep(0.5)
        except PinBridgeError as exc:
            print(type(exc).__name__, exc)
            print("Outcome uncertain:", exc.outcome_unknown)
            print("Connection state:", bridge.state)

            bridge.close()
            answer = input(
                "Restore the bench device; enter new port or press Enter "
                "for the same port (q to quit): "
            ).strip()
            if answer.lower() == "q":
                break

            # Explicit recovery; no replay of the previous write.
            bridge.reconnect(port=answer or None)
            counter = bridge.service("org.example.counter", major=1)
            print("Reconciled value:", counter.read(0)["value"])
except KeyboardInterrupt:
    pass
finally:
    bridge.close()
```

```sh
python session_recovery.py
```

## Observe the result

1. Run with the Nano connected. Confirm the value 42 appears repeatedly.
2. Press the Nano's RESET button while polling. A request may time out or a later request may report a lost session. The exact exception and timing depend on the link and driver.
3. When the recovery prompt appears, leave the same Nano connected and press Enter. The client performs startup and discovery again; the reconciled value should be zero after a board reset.
4. Repeat with a USB disconnect and reconnect. If the OS assigns a different port, enter the new one at the prompt. Confirm the observed value rather than assuming the old one was restored.
5. Press Ctrl+C to quit. If the reopen fails, the error exits the program; correct the port or connection and run again.

This program is deliberately for a known, harmless bench service. A board reset is not guaranteed on every serial reopening.

## How it works

The initial write is made only once. If a request is interrupted, `outcome_unknown` indicates that the caller may not know what the device executed. The program stops using the old session and closes its transport before asking the operator whether to reopen. The client checks the expected application identity and discovers the service again.

The old `counter` was associated with a particular connection generation. It must be replaced with a fresh handle after reconnect. Analogously, reacquire GPIO and RPC views, and repeat facade setup for mapped channels. This program performs a fresh read to reconcile the actual state before any decision about additional writes; the old value is not automatically restored.

## Experiments

- Repeat the reset and see whether the exact fault changes.
- In a disposable test, preserve the old counter in another variable before reconnect; try its read method afterwards. Expect the library to reject the stale handle, then read through the newly acquired counter.
- Upload a different application and attempt to recover. The expected identity protects against accidentally invoking the wrong sketch.

See [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}) and [Communication]({{ '/manual/communication/' | relative_url }}). On real equipment, safe-state policy and authorization to reset or reopen must be defined by the application, not inferred from this exercise.
