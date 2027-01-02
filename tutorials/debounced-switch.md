---
title: "6. Debounce a switch on the Arduino"
permalink: /tutorials/debounced-switch/
section: tutorials
---

In Tutorial 3, the host sampled raw switch levels. Mechanical switches often bounce for several milliseconds. Here the Arduino continuously debounces the signal and also counts completed press edges, allowing the host to observe stable state independently of its own polling cadence.

## Objectives and equipment

You need a Nano, USB data cable, breadboard, normally open button and two jumpers. Install [GPIOUtils](https://github.com/topquark22/GPIOUtils) separately from Arduino Library Manager (version 2.4.4 or a compatible version); the library supplies the Debounce class.

With USB disconnected, connect one switch contact to D2 and the opposite contact to GND as in [Tutorial 3]({{ '/tutorials/remote-button/' | relative_url }}). No external pull-up or power supply is required. Use the built-in L LED as local feedback.

This sketch publishes two read-only interfaces: `switch` (stable electrical level) and `pressCount` (a named method returning the number of detected falling edges since reset, modulo 2³²).

## Arduino sketch

Create the sketch `debounced_switch` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
#include <PinBridge.h>
#include <GPIOUtils.h>

constexpr uint8_t BUTTON_PIN = 2;
Debounce button(BUTTON_PIN, INPUT_PULLUP, 25);
PinBridge bridge;
uint32_t presses = 0;
bool ready = false;

ResourceStatus readStable(void*, bool& value) {
  value = button.stable();
  return ResourceStatus::Ok;
}

ServiceStatus readCount(const ServiceRequest& request,
                        ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("value", presses)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const ResourceDescriptor switchResource =
  ResourceBuilder("switch").read(readStable).build();
static const MethodDescriptor countMethod = {"pressCount", ServiceRead};

void setup() {
  button.begin();
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  ready = bridge.setApplicationInfo("DebounceDemo", "1.0.0")
       && bridge.registerResource(switchResource)
       && bridge.registerMethod(countMethod, readCount)
       && bridge.begin();
}

void loop() {
  button.read();
  if (button.fell()) {
    ++presses;
  }
  digitalWrite(LED_BUILTIN, button.stable() ? LOW : HIGH);
  if (ready) {
    bridge.update();
  }
}
```

## Python program

Save this as `debounced_switch.py`, set `PORT` to your Nano's port (for example `"COM6"`), and run it in the virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="DebounceDemo",
               expected_appver="1.0.0") as bridge:
    try:
        while True:
            pressed = bridge.gpio.read("switch") == 0
            count = bridge.rpc.pressCount()["value"]
            print(f"Pressed={pressed}  count={count}")
            sleep(0.5)
    except KeyboardInterrupt:
        pass
```

```sh
python debounced_switch.py
```

## Observe the result

The LED follows the debounced state even when Python is not running. With Python connected, the counter increases by one for each distinct stable press; holding it down does not repeatedly increment the counter. If you press and release several times between host polls, the counter records those falling edges even if the host never sees the intermediate pressed state. The two host queries are separate transactions and need not describe the exact same instant.

## How it works

`button.read()` runs on every loop iteration, not just in the GPIO callback. GPIOUtils requires a changed input to remain stable for the specified debounce interval before accepting it. INPUT_PULLUP means a press is a falling edge. The callback publishes the last debounced level and the getter publishes the accumulated count. Both are quick; no handler waits for a user to press a button.

The LED is now controlled locally rather than by Python. The sketch continues to read the button when the serial session closes. An actual board reset clears the volatile count; reconnecting can cause such a reset.

## Experiments

- Change the host polling delay to two seconds and press the button several times between readings.
- Compare a 25 ms debounce interval with a much shorter interval.
- Replace the counter's result with a getter returning two fields (pressed and count) in one response if a coherent snapshot is required.

See [Named GPIO resources]({{ '/manual/gpio/' | relative_url }}) and [Named methods]({{ '/manual/methods/' | relative_url }}).
