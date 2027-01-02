---
title: "Reference solution: Device endurance tester"
permalink: /workbook/solutions/endurance-tester/
section: workbook
---

[Back to the exercise]({{ '/workbook/endurance-tester/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

The reference fixture is intentionally nothing more than an LED and a loopback through a switch. The first phase begins HIGH. After the settling interval, every loop checks D5 against the commanded output; a mismatch latches a fault and turns D4 off. LOW must complete before incrementing the count.

The contract is EnduranceDemo 1.0.0. State values are idle=0, high=1, low=2, complete=3 and fault=4. The interactive utility keeps one connection open, allowing accepted and rejected commands to be exercised without resetting the board. The watch command prints status until completion, fault, idle or Ctrl+C; Ctrl+C leaves the watch loop but does not itself stop the fixture. Use stop explicitly and read status to verify the output command. Quitting closes the connection and does not stop an active run. The Nano reset button provides an independent stop for this harmless fixture.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>

constexpr uint8_t OUT = 4, FEEDBACK = 5;
PinBridge bridge;
enum State : uint8_t { Idle, High, Low, Complete, Fault };
State state = Idle;
uint16_t requested = 0, completed = 0;
uint32_t enteredAt = 0;
bool ready = false;

void enterState(State next, uint32_t now) {
  state = next;
  enteredAt = now;
  digitalWrite(OUT, next == High ? HIGH : LOW);
}

ServiceStatus start(const ServiceRequest& request, ServiceReply&, void*) {
  uint64_t cycles;
  if (request.fieldCount() != 1 || !request.getUInt("cycles", cycles)
      || cycles < 1 || cycles > 1000 || (state != Idle && state != Complete)) {
    return ServiceStatus::serviceError(256);
  }
  requested = static_cast<uint16_t>(cycles);
  completed = 0;
  enterState(High, millis());
  return ServiceStatus::ok();
}

ServiceStatus stop(const ServiceRequest& request, ServiceReply&, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (state != Fault) enterState(Idle, millis());
  return ServiceStatus::ok();
}

ServiceStatus clearFault(const ServiceRequest& request,
                         ServiceReply&, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (state != Fault) return ServiceStatus::serviceError(256);
  enterState(Idle, millis());
  return ServiceStatus::ok();
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("state", state) || !reply.putUInt("done", completed)
      || !reply.putUInt("requested", requested)
      || !reply.putBool("output", state == High)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor startMethod = {"start", ServiceWrite};
static const MethodDescriptor stopMethod = {"stop", ServiceWrite};
static const MethodDescriptor clearMethod = {"clearFault", ServiceWrite};
static const MethodDescriptor statusMethod = {"testStatus", ServiceRead};

void setup() {
  pinMode(OUT, OUTPUT);
  pinMode(FEEDBACK, INPUT);
  enterState(Idle, millis());
  ready = bridge.setApplicationInfo("EnduranceDemo", "1.0.0")
       && bridge.registerMethod(startMethod, start)
       && bridge.registerMethod(stopMethod, stop)
       && bridge.registerMethod(clearMethod, clearFault)
       && bridge.registerMethod(statusMethod, status)
       && bridge.begin();
}

void loop() {
  uint32_t now = millis();
  if (state == High || state == Low) {
    uint32_t elapsed = now - enteredAt;
    bool expected = state == High;
    if (elapsed >= 50 && (digitalRead(FEEDBACK) == HIGH) != expected) {
      enterState(Fault, now);
    } else if (elapsed >= 250) {
      if (state == High) {
        enterState(Low, now);
      } else if (++completed == requested) {
        enterState(Complete, now);
      } else {
        enterState(High, now);
      }
    }
  }
  if (ready) bridge.update();
}
```

## Python program

Save this as `endurance_tester.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge, ServiceError

PORT = "/dev/ttyUSB0"
names = ("idle", "high", "low", "complete", "fault")

with PinBridge(port=PORT, expected_app="EnduranceDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc

    def show():
        s = rpc.testStatus()
        print(names[s["state"]], f"{s['done']}/{s['requested']}", s["output"])
        return s["state"]

    while True:
        parts = input("start N | stop | clear | status | watch | quit: ").split()
        if not parts:
            continue
        try:
            if parts == ["quit"]:
                break
            if len(parts) == 2 and parts[0] == "start":
                rpc.start(cycles=int(parts[1]))
                show()
            elif parts == ["stop"]:
                rpc.stop()
                show()
            elif parts == ["clear"]:
                rpc.clearFault()
                show()
            elif parts == ["status"]:
                show()
            elif parts == ["watch"]:
                try:
                    while show() in (1, 2):
                        sleep(0.1)
                except KeyboardInterrupt:
                    pass
            else:
                print("Unknown command")
        except (ServiceError, ValueError) as exc:
            print("Rejected:", exc)
```

```sh
python endurance_tester.py
```

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
