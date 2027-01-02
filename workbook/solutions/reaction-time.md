---
title: "Reference solution: Reaction-time tester"
permalink: /workbook/solutions/reaction-time/
section: workbook
---

[Back to the exercise]({{ '/workbook/reaction-time/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

This solution uses GPIOUtils for continuously debounced switch input and an Arduino-owned state machine. The host polls once per 100 ms, but the timer is independent of the host. The pseudorandom generator is seeded from the first arm time; it is intentionally not cryptographically random.

The contract is ReactionDemo 1.0.0. State values are idle=0, waiting=1, cue=2, completed=3, early=4 and timeout=5. Start is WRITE, status is READ; group 66 error 256 rejects a premature or held-button start.

At exactly the five-second deadline, timeout wins over a simultaneous observed press. The LED is off after all outcomes. USB reopening can reset the Nano; preserving trial data across an actual reset is outside this example.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>
#include <GPIOUtils.h>

Debounce button(2, INPUT_PULLUP, 20);
PinBridge bridge;
enum State : uint8_t { Idle, Waiting, Cue, Done, Early, Timeout };
State state = Idle;
uint32_t started = 0, waitMs = 0, cueAt = 0, resultMs = 0;
bool ready = false, seeded = false;

ServiceStatus startTrial(const ServiceRequest& request,
                         ServiceReply&, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!button.stable() || state == Waiting || state == Cue) {
    return ServiceStatus::serviceError(256);
  }
  if (!seeded) {
    randomSeed(millis() + 1);
    seeded = true;
  }
  waitMs = static_cast<uint32_t>(random(1000, 3001));
  started = millis();
  state = Waiting;
  return ServiceStatus::ok();
}

ServiceStatus trialStatus(const ServiceRequest& request,
                          ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("state", state)
      || (state == Done && !reply.putUInt("ms", resultMs))) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor startMethod = {"startTrial", ServiceWrite};
static const MethodDescriptor statusMethod = {"trialStatus", ServiceRead};

void setup() {
  button.begin();
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  ready = bridge.setApplicationInfo("ReactionDemo", "1.0.0")
       && bridge.registerMethod(startMethod, startTrial)
       && bridge.registerMethod(statusMethod, trialStatus)
       && bridge.begin();
}

void loop() {
  button.read();
  uint32_t now = millis();
  if (state == Waiting) {
    if (button.fell()) {
      state = Early;
    } else if (now - started >= waitMs) {
      digitalWrite(LED_BUILTIN, HIGH);
      cueAt = millis();
      state = Cue;
    }
  } else if (state == Cue) {
    if (now - cueAt >= 5000) {
      state = Timeout;
    } else if (button.fell()) {
      resultMs = now - cueAt;
      state = Done;
    }
    if (state != Cue) digitalWrite(LED_BUILTIN, LOW);
  }
  if (ready) bridge.update();
}
```

## Python program

Save this as `reaction_time.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from statistics import mean, median
from time import sleep
from pypinbridge import PinBridge, ServiceError

PORT = "/dev/ttyUSB0"
results = []

with PinBridge(port=PORT, expected_app="ReactionDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    while len(results) < 5:
        input("Release the button, then press Enter to arm: ")
        try:
            rpc.startTrial()
        except ServiceError as exc:
            if (exc.group, exc.code) != (66, 256):
                raise
            print("Cannot arm yet")
            continue
        while True:
            status = rpc.trialStatus()
            state = status["state"]
            if state == 3:
                results.append(status["ms"])
                print(f"{results[-1]} ms")
                break
            if state in (4, 5):
                print("False start" if state == 4 else "Timeout")
                break
            if state == 0:
                raise RuntimeError("Unexpected idle state")
            sleep(0.1)

print("Trials:", results)
print(f"Mean: {mean(results):.1f} ms")
print(f"Median: {median(results):.1f} ms")
```

```sh
python reaction_time.py
```

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
