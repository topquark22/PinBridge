---
title: "8. Autonomous control with remote configuration"
permalink: /tutorials/autonomous-control/
section: tutorials
---

In the first LED project, Python decided the timing of every transition. In this project the Arduino owns timing and continues running when Python stops. A host application sets the blink interval and inspects the current configuration.

## Objectives and equipment

Use a classic Nano with USB data cable and the installed libraries. No external wiring is required. The loop implements a nonblocking LED oscillator using the built-in L LED.

The application contract is AutonomousBlink 1.0.0:

| Method | Operation | Arguments | Results |
|---|---|---|---|
| setInterval | WRITE | ms: integer 100–5000 | None |
| status | READ | None | ms, on |

The interval is the time between LED transitions (half of a full blink cycle). The startup interval is 500 ms.

## Arduino sketch

Create the sketch `autonomous_control` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
#include <PinBridge.h>

PinBridge bridge;
uint32_t intervalMs = 500;
uint32_t lastChange = 0;
bool ledOn = false;
bool ready = false;

ServiceStatus setInterval(const ServiceRequest& request,
                          ServiceReply&, void*) {
  uint64_t ms;
  if (request.fieldCount() != 1 || !request.getUInt("ms", ms)
      || ms < 100 || ms > 5000) {
    return ServiceStatus::serviceError(256);
  }
  intervalMs = static_cast<uint32_t>(ms);
  return ServiceStatus::ok();
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("ms", intervalMs) || !reply.putBool("on", ledOn)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor intervalMethod = {"setInterval", ServiceWrite};
static const MethodDescriptor statusMethod = {"status", ServiceRead};

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  lastChange = millis();
  ready = bridge.setApplicationInfo("AutonomousBlink", "1.0.0")
       && bridge.registerMethod(intervalMethod, setInterval)
       && bridge.registerMethod(statusMethod, status)
       && bridge.begin();
}

void loop() {
  uint32_t now = millis();
  if (now - lastChange >= intervalMs) {
    lastChange = now;
    ledOn = !ledOn;
    digitalWrite(LED_BUILTIN, ledOn ? HIGH : LOW);
  }
  if (ready) {
    bridge.update();
  }
}
```

## Python program

Save this as `autonomous_control.py`, set `PORT` to the actual serial port, and run it using your installed Python environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="AutonomousBlink",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    for ms in (250, 1000, 150):
        rpc.setInterval(ms=ms)
        status = rpc.status()
        print(status)
        assert status["ms"] == ms
        sleep(4)

print("Closed the connection; watch the LED.")
```

```sh
python autonomous_control.py
```

## Observe the result

The LED begins blinking by itself at startup. The host changes its interval to 250 ms, then 1000 ms, then 150 ms. After the host exits, the LED should continue blinking at the most recently configured interval if the board remains powered and does not reset. Pressing reset restores the 500 ms startup interval.

## How it works

The Arduino computes elapsed local time with unsigned subtraction, which works across the millis() wraparound for these short intervals. No delay in loop blocks serial servicing. A late iteration simply moves the transition to the current tick, rather than attempting to catch up by toggling several times rapidly.

The setter validates the interval then updates one variable. Both callbacks run synchronously within the same loop, so there is no concurrent manipulation of that variable in this sketch. A new interval applies the next time the elapsed-time condition is met. The status getter reports a snapshot of the logical LED state and interval.

This is a general design pattern: place timing, input conditioning and any required fail-safe behavior on the controller. Publish a small remote configuration and observation interface. PinBridge complements autonomous operation rather than replacing loop().

## Experiments

- Change the host polling/sleep interval and verify that it does not determine the LED cycle.
- Try the minimum and maximum permitted interval.
- Add a validated enable/disable method; define what disabling does to the physical output.
- Stop Python without unplugging the Nano, then reset the board and compare behavior.

See [Named methods]({{ '/manual/methods/' | relative_url }}) and [Communication]({{ '/manual/communication/' | relative_url }}).
