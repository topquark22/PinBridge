---
title: "7. Migrate an RPi.GPIO program"
permalink: /tutorials/rpi-gpio-migration/
section: tutorials
---

If you already have a Python application written for Raspberry Pi's RPi.GPIO interface, it may be possible to run its digital GPIO logic through an Arduino instead. The mapping is explicit: the logical Pi channel number identifies a registered resource, not an Arduino pin number.

## Objectives and equipment

- Use the compatible PyPinBridge GPIO facade and a TOML mapping.
- Retain the original application's BCM channel numbers while moving the hardware to the Nano.

Use a Nano, USB cable, normally open push button and jumpers. A physical Raspberry Pi is optional; the host can be a PC. Wire D2 to one switch contact, and the other switched contact to Nano GND, with USB unplugged. Use the built-in LED on D13. Do not electrically connect Pi GPIO to Nano pins for this example.

Originally an RPi.GPIO program might have used BCM17 for a push button and BCM18 for an LED. The mapping below preserves those logical channels but directs them to the Nano's fixed resources, whose physical pins are D2 and D13.

## Arduino sketch

Create the sketch `rpi_gpio_migration` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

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

## Host mapping

Save the following as `migration.toml` in the same working directory. It supplies a default port; the script below selects the actual one.

```toml
[connection]
port = "/dev/ttyUSB0"

[device]
app = "Minimal"
appver = "1.0.0"

[gpio.bcm_to_resource."17"]
name = "switch"
kind = "fixed-input"
pull = "up"
cleanup = "local-only"

[gpio.bcm_to_resource."18"]
name = "led"
kind = "fixed-output"
cleanup = "local-only"
```

## Python program

Save this as `rpi_gpio_migration.py`, set `PORT` to your Nano's port (for example `"COM6"`), and run it in the virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
import pypinbridge.GPIO as GPIO

PORT = "/dev/ttyUSB0"

# Use the TOML file for the mapping and set the actual port here.
GPIO.configure(config="migration.toml", port=PORT)
GPIO.setmode(GPIO.BCM)

try:
    GPIO.setup(17, GPIO.IN, pull_up_down=GPIO.PUD_UP)
    GPIO.setup(18, GPIO.OUT, initial=GPIO.LOW)

    for _ in range(50):
        pressed = GPIO.input(17) == GPIO.LOW
        GPIO.output(18, GPIO.HIGH if pressed else GPIO.LOW)
        sleep(0.1)
    GPIO.output(18, GPIO.LOW)
    GPIO.cleanup()
finally:
    GPIO.close()
```

```sh
python rpi_gpio_migration.py
```

## Observe the result

For about five seconds or longer depending on serial latency, the LED follows the button. On a successful run it ends LOW, local bindings are cleaned up and the connection is closed.

## How it works

The original application changes its import from `import RPi.GPIO as GPIO` to `import pypinbridge.GPIO as GPIO` and adds configuration/connection lifecycle code. The digital setup/input/output calls use the same BCM numbers. The fixed-input declaration in TOML must accurately reflect the sketch's INPUT_PULLUP wiring. The fixed output is initialized LOW by the facade; no unsupported MODE callback is invoked on a fixed resource.

The GPIO mapping is not a claim of electrical or API equivalence. A Nano can have different voltage levels and timing. The supported facade is a subset of RPi.GPIO, not a full replacement; edge detection, callbacks and other unsupported features must be redesigned using appropriate local sketch logic and documented APIs. Cleanup for these mappings is local-only and does not itself switch the LED off.

## Experiments

- Switch to GPIO.BOARD numbering and use channels 11 and 12 in place of BCM17 and BCM18.
- Change the mapping from BCM18 to BCM23 and update only the host application; leave the sketch alone.
- Identify unsupported features in an existing Pi project before migrating it.

See [Raspberry Pi integration]({{ '/manual/raspberry-pi/' | relative_url }}) and [Configuration]({{ '/manual/configuration/' | relative_url }}).
