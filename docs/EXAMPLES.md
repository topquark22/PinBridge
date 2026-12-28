# Included example sketches

[Documentation index](README.md)

Each example is a complete Arduino sketch. Select the classic Nano and
the correct processor and serial port before uploading. Only the
registered resources and operations are available to the host.

| Sketch | Demonstrates | Additional library |
|---|---|---|
| [minimal](../examples/minimal/minimal.ino) | Fixed digital input and output callbacks | None |
| [basic_gpio](../examples/basic_gpio/basic_gpio.ino) | GPIOUtils Debounce used by the sketch | GPIOUtils |
| [named_methods](../examples/named_methods/named_methods.ino) | Calling sketch-defined application methods by name | None |

All examples require PinBridge and TinyCBOR-Embedded. Follow
[Installation](GETTING_STARTED.md) first.

## minimal

Application identity: Minimal, version 1.0.0.

| Resource | Provider | Operations |
|---|---|---|
| switch | Nano D2, INPUT_PULLUP | Digital read |
| led | LED_BUILTIN (Nano D13), initialized LOW | Digital write |

The sketch sets the pin modes in setup(). No MODE or RELEASE callbacks
are registered; these resources are fixed. Connect a switch between D2
and GND, or leave D2 unconnected for the LED test. The switch returns
the electrical level (HIGH when released, LOW when pressed).
The LED is writable but not readable through PinBridge.

Using PyPinBridge:

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    print(bridge.arduino.digitalRead("switch"))
    bridge.arduino.digitalWrite("led", 1)
    bridge.arduino.digitalWrite("led", 0)
```

## basic_gpio

This example uses the separate
[GPIOUtils library](https://github.com/topquark22/GPIOUtils).
Install GPIOUtils in your Arduino sketchbook in addition to the
two required libraries.

The sketch constructs Debounce for Nano D2 with INPUT_PULLUP and a
25 ms debounce interval:

```cpp
Debounce button(2, INPUT_PULLUP, 25);
```

button.begin() initializes the input. The sketch calls button.read()
in each loop, before servicing PinBridge. The button resource's read
callback returns button.stable(), not a fresh direct digitalRead().
The host receives the stable logic level; it need not implement the
debounce algorithm.

| Resource | Provider | Operations |
|---|---|---|
| button | Debounced Nano D2 input | Digital read |
| led | LED_BUILTIN | Digital write |

The sketch leaves the default application identity (PinBridge, 1.0.0).
The resource name is button, not switch, and the built-in LED has no
read, configure or release callback. The example configures the LED
as OUTPUT but does not explicitly set an initial output level.

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="PinBridge",
               expected_appver="1.0.0") as bridge:
    print(bridge.arduino.digitalRead("button"))
    bridge.arduino.digitalWrite("led", 0)
```

If adapting the example for a real actuator, initialize its output to
the appropriate safe state before exposing the resource.

## named_methods

Application identity: ThresholdDemo, version 1.0.0.

The sketch owns a Controller object with a uint16_t threshold initialized
to zero. It exposes two methods bound to that object via a context pointer:

| Method | Operation | Arguments | Result |
|---|---|---|---|
| setThreshold | WRITE | value: integer 0–1023 | None |
| getThreshold | READ | None | value: current threshold |

The write handler checks its exact argument count, type and range
before invoking Controller::setThreshold(). Invalid arguments return
the method-specific service error 256. The read handler rejects
arguments with management error 3.

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    print(bridge.methods())
    bridge.rpc.setThreshold(value=42)
    print(bridge.rpc.getThreshold()["value"])
```

The keyword-argument interface requires a PyPinBridge build supporting
`bridge.rpc`; see [Named methods](METHODS.md#invoke-from-pypinbridge) for
compatibility with PyPinBridge 1.0.0 and the explicit invocation API.

No GPIO resources are registered by this sketch. Group 64 is absent,
while the metadata and named-method services remain available.

## Paired RPC example

The [RPC example in PyPinBridge](https://github.com/topquark22/PyPinBridge/tree/main/examples/rpc)
contains both the Arduino sketch and its Python client. It demonstrates
calling a single sketch-defined C++ function with two arguments and
receiving its return value in the same RPC transaction. No GPIO wiring
is required. Upload the paired RpcDemo sketch, then use the dedicated
RPC interface from the current PyPinBridge source:

```python
from pypinbridge import RPC

with RPC(port="COM3", app="RpcDemo", appver="1.0.0") as rpc:
    print(rpc.add(a=17, b=25)["result"])  # 42
```

## Raspberry Pi compatibility test

PyPinBridge provides an optional RPi.GPIO-compatible facade. It maps
explicit BCM or BOARD numbering to registered resource names; it does not
use the Raspberry Pi's GPIO header. With Minimal running, use the
companion repository's test:

```sh
python tests/rpi_gpio.py --port /dev/ttyUSB0
```

For basic_gpio, add --sketch basic_gpio. Add --check-input to exercise
switch/button press and release in both numbering modes. See
[PyPinBridge's RPi.GPIO guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/RPI_GPIO.md)
for supported operations, configuration and cleanup semantics.

See [Testing](TESTING.md) for compilation and regression checks.
