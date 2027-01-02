---
title: "3. Read a push button"
permalink: /tutorials/remote-button/
section: tutorials
---

Connect an actual input to the Nano and read it remotely. This project uses a push button with the internal pull-up resistor, and the built-in LED as feedback.

## Objectives and equipment

- Understand fixed inputs, pull-ups and active-low wiring.
- Read a named resource from Python and use that result to drive another resource.

Use a Nano, USB cable, normally open push button, breadboard and jumper wires. Unplug USB before wiring.

| From | To |
|---|---|
| Nano D2 | One switched contact of push button |
| Other switched contact | Nano GND |

For a four-leg tactile switch, identify the two contacts that are joined only when it is pressed; do not use two permanently connected legs. No external supply or resistor is necessary; D2 is configured as INPUT_PULLUP. Nothing should connect D2 directly to 5 V. The L LED on D13 is built in.

## Arduino sketch

Create a new sketch named `remote_button` and replace its contents with the following. Verify and upload it to the classic Arduino Nano. Close Serial Monitor before running the host program.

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

Save this as `remote_button.py` in your host working directory. Set `PORT` to the Nano's actual serial port (for example `"COM6"` on Windows). Run it using the virtual environment described in [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    io = bridge.arduino
    previous = None
    try:
        while True:
            pressed = io.digitalRead("switch") == io.LOW
            if pressed != previous:
                print("Pressed" if pressed else "Released")
                io.digitalWrite("led", io.HIGH if pressed else io.LOW)
                previous = pressed
            sleep(0.05)
    except KeyboardInterrupt:
        io.digitalWrite("led", io.LOW)
```

```sh
python remote_button.py
```

## Observe the result

Press and hold the button. The L LED turns on and the program prints Pressed. Release it: the LED turns off and Released appears. Stop with Ctrl+C while the connection is healthy.

## How it works

Released, the internal pull-up makes D2 HIGH; closed, the switch connects D2 to ground, making it LOW. The read callback returns the electrical logic level, not the logical pressed state. The host converts active-low logic into a Boolean and writes the LED only on a detected change.

Polling is not equivalent to a hardware edge interrupt. Very brief presses can be missed and mechanical contact bounce can cause extra transitions. The debounce tutorial addresses this at the source.

## Experiments

- Try a longer sleep interval and observe any lag or missed short presses.
- Invert the LED behavior without changing the sketch.
- Replace the Arduino-style read with `bridge.gpio.read("switch")`; that interface also returns the logic level.

See [Named GPIO resources]({{ '/manual/gpio/' | relative_url }}).
