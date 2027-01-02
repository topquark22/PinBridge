---
title: "Named GPIO resources"
permalink: /manual/gpio/
section: manual
---

A PinBridge GPIO resource is a **named logical signal or control** that the sketch explicitly exposes. It can represent a physical pin, a filtered input, a cached sensor value or a virtual control. It is not an implicit mapping of every Arduino pin onto the host.

Use named GPIO when the application is naturally expressed in terms of reading or changing a signal. If the operation instead means something like "enable the alarm" or "set the temperature threshold", consider a [named method]({{ '/manual/methods/' | relative_url }}) that encapsulates the application semantics.

## The resource model

The sketch chooses the name, the supported operations and how they behave. It owns the pin modes, peripheral configuration and any application state. PinBridge advertises capabilities based on the callbacks registered by the sketch and dispatches valid requests to those callbacks.

| Layer | Example using Minimal |
|---|---|
| Hardware | Nano D2 and D13 |
| Provider | C++ callbacks reading D2 and writing the built-in LED |
| Registered resource | `switch` and `led` |
| Remote API | `bridge.gpio.read("switch")` and `bridge.gpio.write("led", 1)` |

The client never supplies the physical pin numbers. A resource may advertise any meaningful combination of available operations. A capability indicates that an operation is implemented, not that the current provider state or electrical conditions allow it right now.

Names are case-sensitive, unique within the GPIO registry, 1–24 ASCII characters long, starting with an alphanumeric character and then allowing alphanumeric characters, underscore, period and hyphen. Named methods have a separate namespace.

## Choose fixed or configurable resources

A **fixed-function** resource is initialized locally by the sketch. The provider may offer only a read, write, analog read or analog output. No host MODE command is required or appropriate. Prefer this design where the operation's direction and electrical semantics must remain under sketch control.

A **configurable** resource deliberately exposes mode changes. The provider implements and checks the runtime mode, validates operations against its state and optionally defines explicit release behavior. It is useful when a host must change the direction or pull-up selection.

For instance, changing a fixed temperature sensor's pin mode would normally be meaningless and potentially harmful. A configure callback for a deliberately general-purpose test connector is a different design.

## Register fixed resources on the controller

Study the complete Minimal sketch that you uploaded in [Installation]({{ '/manual/installation/' | relative_url }}). It represents the simplest combined input/output interface.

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

The [example source](https://github.com/topquark22/PinBridge/blob/main/examples/minimal/minimal.ino) has these properties:

1. The local Arduino code sets pin modes and initializes the LED to LOW.
2. The read callback assigns a Boolean logic value to its reference parameter. The write callback implements the intended electrical output.
3. Each ResourceBuilder creates a static descriptor. No configure or release callback is supplied.
4. The sketch identifies its application contract and checks every registration and begin result before calling update.

A descriptor and its name are borrowed for the duration of registration, not copied. Never pass a temporary built by ResourceBuilder directly to `registerResource()`, or pass a pointer to a local setup variable that will be destroyed. Context objects may be null when not needed; when supplied they must also remain valid.

### Descriptor and ResourceBuilder

ResourceBuilder is a C++11 helper supported in PinBridge 1.1.0 and later. Its methods set the corresponding fields and return a new builder. The following aggregate definition is equivalent to the LED declaration above (use one or the other):

```cpp
static const ResourceDescriptor ledResource = {
  "led", 0, nullptr, nullptr, writeLed, nullptr, nullptr, nullptr
};
```

The structure's fields, in order, are name, mode mask, configure, read, write, analog, pwm and release. The builder is less error-prone with multiple callbacks.

| Builder method | Expected callback signature |
|---|---|
| configure(modes, callback) | ResourceStatus (void*, ResourceMode, bool) |
| read(callback) | ResourceStatus (void*, bool&) |
| write(callback) | ResourceStatus (void*, bool) |
| analogRead(callback) | ResourceStatus (void*, uint16_t&) |
| analogWrite(callback) | ResourceStatus (void*, uint8_t) |
| release(callback) | ResourceStatus (void*) |
| build() | Returns the completed descriptor; store it in long-lived storage |

A null callback means unsupported. Declare a nonzero valid mode mask only when supplying a configure callback; otherwise use zero. Registration is rejected for invalid descriptors, duplicate names, capacity exhaustion or an already active server. The default resource capacity is eight. See [Configuration]({{ '/manual/configuration/' | relative_url }}) for build-time settings.

## Discover and use GPIO from Python

### Native interface

Use the registered name, not a pin number. The native interface gives concise names for operations and is a good default for new PinBridge programs.

```python
from pypinbridge import Capability, PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    gpio = bridge.gpio
    for name, info in gpio.resources().items():
        print(name, info.caps)
        if info.caps & Capability.READ:
            print("Level:", gpio.read(name))

    gpio.write("led", 1)
    gpio.write("led", 0)
```

This uses the Minimal sketch. It inspects read capabilities before reading and then performs deliberate writes to the onboard LED. On normal completion the last write is LOW. There is no `gpio.setup()` call for these fixed resources.

### Arduino-style interface

You may prefer the familiar method names, which wrap exactly the same native operations:

```python
from pypinbridge import PinBridge
from pypinbridge.arduino import HIGH, LOW

with PinBridge(port="/dev/ttyUSB0", expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    io = bridge.arduino
    io.digitalWrite("led", HIGH)
    print(io.digitalRead("switch"))
    io.digitalWrite("led", LOW)
```

The Arduino-style constants belong to the host API; do not confuse them with physical pin numbers. Both views share the same connection and discovery catalogue.

### API and capability summary

| Native GPIO | Arduino-style equivalent | Result/argument |
|---|---|---|
| resources(refresh=False) | Use native resources() | Read-only name-to-ResourceInfo map |
| setup(name, mode, initial=None) | pinMode(name, mode, initial=None) | Configures declared mode; returns None |
| read(name) | digitalRead(name) | Integer 0 or 1 |
| write(name, value) | digitalWrite(name, value) | Boolean or integer 0/1; returns None |
| analog_read(name) | analogRead(name) | Normalized integer 0–1023 |
| pwm(name, duty) | analogWrite(name, duty) | Integer duty 0–255; returns None |
| release(name) | release(name) | Invokes explicit release; returns None |
| cleanup(names) | cleanup(names) | Sequential releases of one name or an iterable of names |

All operations require their registered capability. Import Capability and Mode from pypinbridge.

| Capability | Value | Operation |
|---|---:|---|
| READ | 1 | Digital input |
| WRITE | 2 | Digital output |
| ANALOG | 4 | Analog read |
| PWM | 8 | Analog/PWM output |
| MODE_INPUT | 16 | Configure input |
| MODE_INPUT_PULLUP | 32 | Configure input pull-up |
| MODE_OUTPUT | 64 | Configure output |
| RELEASE | 128 | Explicit provider release |

Capability is an IntFlag: test with bitwise `&`, rather than comparing the entire mask to one possible flag. The resource catalogue describes supported operations, not the currently applied mode.

## Configurable resources and mode control

The firmware provider receives a ResourceMode value, whereas the descriptor contains a bit mask of supported modes. The numbers are not hardware-specific Arduino constants.

| Firmware ResourceMode | Wire value / Python Mode | Descriptor mask |
|---|---:|---|
| Input | 0 / INPUT | ResourceModeInput (1) |
| InputPullUp | 1 / INPUT_PULLUP | ResourceModeInputPullUp (2) |
| Output | 2 / OUTPUT | ResourceModeOutput (4) |

A MODE operation may carry an initial level only for Output. If omitted, the current firmware passes false for that level; do not rely on preserving an old output. The provider chooses how to apply the mode, keeps state and rejects operations that do not make sense.

### Example: a configurable test resource

Use the [configurable_gpio example](https://github.com/topquark22/PinBridge/blob/main/examples/configurable_gpio/configurable_gpio.ino), application `ConfigurableGPIO`, version `1.0.0`. It registers `io` on Nano D4 for input, input pull-up, output, digital read/write and release. The descriptor declares all three modes.

```cpp
struct PinState {
  bool configured;
  ResourceMode mode;
};

PinState state = {false, ResourceMode::Input};

static const ResourceDescriptor ioResource =
  ResourceBuilder("io")
    .configure(ResourceModeInput | ResourceModeInputPullUp |
               ResourceModeOutput, configurePin)
    .read(readPin)
    .write(writePin)
    .release(releasePin)
    .build();
```

This is an excerpt; the complete source linked above supplies the callbacks and startup sequence. The configure handler translates ResourceMode to the hardware mode, sets the output latch before selecting Output, and marks the resource configured. The write handler refuses writes prior to configuration or in a non-output mode. Release returns the pin to input without a pull-up and marks it unconfigured.

With this sketch uploaded, keep D4 disconnected from external circuitry for the first mode-switching test:

```python
from pypinbridge import Mode, PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="ConfigurableGPIO",
               expected_appver="1.0.0") as bridge:
    gpio = bridge.gpio
    gpio.setup("io", Mode.OUTPUT, initial=0)
    gpio.write("io", 1)
    print(gpio.read("io"))
    gpio.write("io", 0)
    gpio.release("io")
```

The printed readback should be 1 provided the pin is functioning as intended. A readback is not a substitute for independent verification of the physical circuit. After release the provider requires a new setup before reading or writing. PinBridge itself does not maintain an inferred current mode.

For your own hardware, document the supported modes before connecting anything. Never configure a pin as output against an external driven signal or assume a generic release action is appropriate for an actuator.

## Analog input and output

Analog readings are normalized unsigned values from 0 through 1023. A provider may normalize a sensor, filter data or return an already normalized measurement. The client does not interpret the value as volts.

The output range is 0 through 255, conventionally a PWM duty value. The wire capability is called PWM even if the provider uses a DAC, peripheral or virtual output. The protocol does not choose PWM frequency, timer, resolution, voltage or pin.

### Example: potentiometer to LED brightness

Upload the [analog_gpio sketch](https://github.com/topquark22/PinBridge/blob/main/examples/analog_gpio/analog_gpio.ino), application `AnalogGPIO`, version 1.0.0. It uses A0 as `pot` and PWM-capable D3 as `led`. With power disconnected and a classic 5 V Nano, connect a 10 kΩ potentiometer across Nano 5 V and GND and its wiper to A0. Connect an LED with a suitable series resistor (for example 330 Ω) from D3 to GND, observing polarity. Do not connect any signal outside the supply rails or connect a bare LED without a current-limiting resistor. The Nano's built-in D13 LED is not a PWM pin in this example.

```python
from time import sleep
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="AnalogGPIO",
               expected_appver="1.0.0") as bridge:
    count = bridge.gpio.analog_read("pot")
    duty = count * 255 // 1023
    print(f"Input {count}; output duty {duty}")
    bridge.gpio.pwm("led", duty)
    sleep(1)
    bridge.gpio.pwm("led", 0)
```

The sketch initializes both resources and PWM output to zero. This program takes one reading and sets brightness for a second; it does not implement a continuous controller. Duty is a count, not measured output voltage. For continuous local control, prefer sampling and adjusting within the sketch and expose conditions/targets through the host interface.

## Processed and virtual resources

The [basic_gpio example](https://github.com/topquark22/PinBridge/blob/main/examples/basic_gpio/basic_gpio.ino) uses GPIOUtils's Debounce object on D2. Its loop samples the switch every iteration and the callback returns the debounced stable value. The host does not implement debouncing in Python.

In 1.2.1, the sketch explicitly identifies as `BasicGPIO`, version `1.0.0`, with names `button` and `led`. The released 1.1.0 and 1.2.0 versions of that sketch report the default `PinBridge`, version `1.1.0`; see [Versioning]({{ '/introduction/versioning/' | relative_url }}). Do not use the Minimal switch mapping for this sketch.

This design generalizes: expose a cached sensor result, a virtual logic signal or normalized control through a meaningful resource name. The sketch owns the sampling rate, filtering, calibration and hardware constraints.

## Provider errors and release

Provider callbacks return ResourceStatus::Ok (0) on success. They can reject an operation with Unsupported (3), BadMode (4), BadValue (5), NotConfigured (6), WrongMode (7), Failed (8) or Busy (9). For reads, assign the output value before returning Ok. An out-of-range analog result becomes FAILED. The dispatcher may also reject an unknown resource or undeclared capability without invoking the provider.

Release is an optional explicit callback; it should implement the documented application policy. Native `cleanup(names)` requires explicit names, validates RELEASE capability and invokes selected releases sequentially. It is not a transactional batch and the fixed Minimal resources do not implement it. Close, reconnect, session establishment and firmware end() do not invoke releases.

Never rely solely on a remote write, acknowledgement or Python cleanup to keep a hazardous device safe. Put appropriate local timeouts, limits, interlocks or fail-safe behavior in the sketch/hardware. If an operation fails, observe actual state before retrying; see [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}).

The [Raspberry Pi integration chapter]({{ '/manual/raspberry-pi/' | relative_url }}) explains how these capabilities can be mapped to the supported RPi.GPIO subset. For the exact C++ and Python interfaces, consult the [resource descriptor reference](https://github.com/topquark22/PinBridge/blob/main/docs/GPIO.md) and [native GPIO reference](https://github.com/topquark22/PyPinBridge/blob/main/docs/NATIVE_GPIO.md).
