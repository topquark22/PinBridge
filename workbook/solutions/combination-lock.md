---
title: "Reference solution: Electronic combination lock"
permalink: /workbook/solutions/combination-lock/
section: workbook
---

[Back to the exercise]({{ '/workbook/combination-lock/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

This design treats a gesture as a complete press/release cycle. If both buttons are observed during one gesture, it is discarded. Encoding the symbols in four bits makes ABBA equal to binary 0110 (decimal 6). A correct entry enters an unlocked state for three seconds. The lockout and unlocked timers are local.

The contract is LockDemo 1.0.0. Mode codes are locked=0, unlocked=1 and lockout=2. setCode accepts value 0–15, with 256 indicating an invalid code, busy state or active gesture. A Python command loop allows configuration and observation in one serial session, including deliberately rejected test requests; the host accepts only four public demonstration symbols.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>
#include <GPIOUtils.h>

Debounce a(2, INPUT_PULLUP, 25), b(3, INPUT_PULLUP, 25);
PinBridge bridge;
enum Mode : uint8_t { Locked, Unlocked, Lockout };
Mode mode = Locked;
uint8_t code = 6, entered = 0, length = 0, failures = 0;
uint8_t gesture = 0;  // bit 0 = A, bit 1 = B
uint32_t changedAt = 0;
bool ready = false, releaseGate = false;

ServiceStatus setCode(const ServiceRequest& request,
                      ServiceReply&, void*) {
  uint64_t value;
  if (request.fieldCount() != 1 || !request.getUInt("value", value)
      || value > 15 || mode != Locked || length || gesture
      || releaseGate || !a.stable() || !b.stable()) {
    return ServiceStatus::serviceError(256);
  }
  code = static_cast<uint8_t>(value);
  return ServiceStatus::ok();
}

ServiceStatus lockStatus(const ServiceRequest& request,
                         ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("mode", mode) || !reply.putUInt("length", length)
      || !reply.putUInt("failures", failures)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor setMethod = {"setCode", ServiceWrite};
static const MethodDescriptor statusMethod = {"lockStatus", ServiceRead};

void acceptSymbol(uint8_t bit, uint32_t now) {
  entered = (entered << 1) | bit;
  if (++length != 4) return;
  if (entered == code) {
    failures = 0;
    mode = Unlocked;
    changedAt = now;
    digitalWrite(LED_BUILTIN, HIGH);
  } else if (++failures >= 3) {
    mode = Lockout;
    changedAt = now;
  }
  length = entered = 0;
}

void setup() {
  a.begin();
  b.begin();
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  ready = bridge.setApplicationInfo("LockDemo", "1.0.0")
       && bridge.registerMethod(setMethod, setCode)
       && bridge.registerMethod(statusMethod, lockStatus)
       && bridge.begin();
}

void loop() {
  a.read();
  b.read();
  uint8_t pressed = (!a.stable() ? 1 : 0) | (!b.stable() ? 2 : 0);
  uint32_t now = millis();
  if (mode != Locked) {
    gesture = 0;
    releaseGate = true;
    uint32_t period = mode == Unlocked ? 3000 : 10000;
    if (now - changedAt >= period) {
      mode = Locked;
      failures = 0;
      digitalWrite(LED_BUILTIN, LOW);
    }
  } else if (releaseGate) {
    if (!pressed) releaseGate = false;
  } else if (pressed) {
    gesture |= pressed;
  } else if (gesture) {
    if (gesture == 1 || gesture == 2) {
      acceptSymbol(gesture == 2 ? 1 : 0, now);
    }
    gesture = 0;
  }
  if (ready) bridge.update();
}
```

## Python program

Save this as `combination_lock.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge, ServiceError

PORT = "/dev/ttyUSB0"
names = ("locked", "unlocked", "lockout")

with PinBridge(port=PORT, expected_app="LockDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc

    def show():
        s = rpc.lockStatus()
        print(names[s["mode"]], "length", s["length"],
              "failures", s["failures"])

    while True:
        parts = input("status | code ABBA | raw 16 | watch | quit: ").split()
        if not parts:
            continue
        if parts == ["quit"]:
            break
        try:
            if parts == ["status"]:
                show()
            elif parts == ["watch"]:
                try:
                    while True:
                        show()
                        sleep(0.25)
                except KeyboardInterrupt:
                    pass
            elif len(parts) == 2 and parts[0] in ("code", "raw"):
                if parts[0] == "code":
                    if len(parts[1]) != 4 or any(x not in "AB" for x in parts[1]):
                        print("Enter four A/B symbols")
                        continue
                    value = int(parts[1].replace("A", "0").replace("B", "1"), 2)
                else:
                    value = int(parts[1])
                rpc.setCode(value=value)
                print("Changed")
            else:
                print("Unknown command")
        except (ServiceError, ValueError) as exc:
            print("Rejected:", exc)
```

```sh
python combination_lock.py
```

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
