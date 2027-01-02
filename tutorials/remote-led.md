---
title: "2. Control an LED from the host"
permalink: /tutorials/remote-led/
section: tutorials
---

This project uses a named GPIO resource rather than a named method. The Python program determines when the LED turns on and off, while the sketch controls the physical pin.

## Objectives and equipment

- Register a fixed digital output with a write callback.
- Control it using named GPIO operations, without transmitting Arduino pin numbers.

Use a classic Nano and USB data cable, with the libraries installed. The LED marked L on the Nano is connected internally to D13; no external wiring is required. The TX and RX lamps are not the controlled LED.

The sketch also exposes a fixed input named `switch` on D2 for the next tutorial. Leave that pin unconnected for now.

## Arduino sketch

Create a new sketch named `remote_led` and replace its contents with the following. Verify and upload it to the classic Arduino Nano. Close Serial Monitor before running the host program.

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

ResourceStatus readSwitch(void*, bool& value) {
  value = digitalRead(2) == HIGH;
  return ResourceStatus::Ok;
}

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor switchResource =
  ResourceBuilder("switch").read(readSwitch).build();

static const ResourceDescriptor ledResource =
  ResourceBuilder("led").write(writeLed).build();

void setup() {
  pinMode(2, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  ready = bridge.setApplicationInfo("Minimal", "1.0.0")
       && bridge.registerResource(switchResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```


## Python program

Save this as `remote_led.py` in your host working directory. Set `PORT` to the Nano's actual serial port (for example `"COM6"` on Windows). Run it using the virtual environment described in [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    gpio = bridge.gpio
    print(gpio.resources())
    for _ in range(5):
        gpio.write("led", 1)
        sleep(0.5)
        gpio.write("led", 0)
        sleep(0.5)
```

```sh
python remote_led.py
```

## Observe the result

The L LED blinks five times, with about half a second in each state, and ends off on successful completion. The discovered resource catalogue includes `led` and `switch`.

## How it works

`ResourceBuilder("led").write(writeLed)` declares only the WRITE capability. PinBridge passes a Boolean to the callback; the callback translates it into Arduino HIGH or LOW. The sketch configures the pin at startup, so the client never calls `pinMode` or sets up this fixed resource.

The resource name is the contract. You could change the physical output pin in the sketch without changing the Python program. Unlike a traditional remote pin protocol, Python cannot arbitrarily drive other Nano pins.

Closing a session is not a hardware action. If a communication failure occurs while the LED is on, it can remain on until a reset or a new successful write. For consequential outputs use a local safety policy, not host-side timing.

## Experiments

- Change the blink period and number of repetitions.
- Use `bridge.arduino.digitalWrite("led", bridge.arduino.HIGH)` instead of the native GPIO write, and the corresponding LOW operation.
- Try to read the write-only resource to see how unsupported capabilities are reported.

See [Named GPIO resources]({{ '/manual/gpio/' | relative_url }}).
