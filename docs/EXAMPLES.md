# Included example sketches

[Documentation index](README.md)

Each example is a complete Arduino sketch. Select the classic Nano and
the correct processor and serial port before uploading. Only the
registered resources and operations are available to the host.

| Sketch | Demonstrates | Additional library |
|---|---|---|
| [minimal](../examples/minimal/minimal.ino) | Fixed digital input and output callbacks | None |
| [basic_gpio](../examples/basic_gpio/basic_gpio.ino) | GPIOUtils Debounce used by the sketch | GPIOUtils |
| [configurable_gpio](../examples/configurable_gpio/configurable_gpio.ino) | Change resource modes, read/write and release | None |
| [analog_gpio](../examples/analog_gpio/analog_gpio.ino) | ADC input and PWM output | None |
| [named_methods](../examples/named_methods/named_methods.ino) | Calling sketch-defined application methods by name | None |
| [custom_service](../examples/custom_service/custom_service.ino) | Versioned application service with numeric commands | None |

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

Application identity: BasicGPIO, version 1.0.0 (PinBridge 1.2.1 or later).
This identity is independent of the library version. The 1.1.0 and 1.2.0
released versions of this sketch report the default library identity,
PinBridge 1.1.0 (see [compatibility](COMPATIBILITY.md)).
The resource name is button, not switch, and the built-in LED has no
read, configure or release callback. The example configures the LED
as OUTPUT but does not explicitly set an initial output level.

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="BasicGPIO",
               expected_appver="1.0.0") as bridge:
    print(bridge.arduino.digitalRead("button"))
    bridge.arduino.digitalWrite("led", 0)
```

If adapting the example for a real actuator, initialize its output to
the appropriate safe state before exposing the resource.

## configurable_gpio

Application identity: ConfigurableGPIO, version 1.0.0.

The sketch registers resource io on Nano D4. It supports INPUT,
INPUT_PULLUP and OUTPUT modes, digital read and write, and explicit
release. The provider tracks the current mode and configuration state.
Digital reads work in any configured mode, while writes require OUTPUT.

Leave D4 unconnected for the following test. Do not connect D4 directly
to GND, 5 V or another output while changing its mode or output level.
The internal pull-up makes an unconnected input read HIGH.

```python
from pypinbridge import PinBridge, Mode

with PinBridge(port="COM3", expected_app="ConfigurableGPIO",
               expected_appver="1.0.0") as bridge:
    gpio = bridge.gpio
    gpio.setup("io", Mode.INPUT_PULLUP)
    print(gpio.read("io"))  # 1
    gpio.setup("io", Mode.OUTPUT, initial=0)
    print(gpio.read("io"))  # 0
    gpio.write("io", 1)
    print(gpio.read("io"))  # 1
    gpio.release("io")
```

Release sets D4 to INPUT with its pull-up disabled and clears the
provider's configured state. Read and write before configuration or
after release return NOT_CONFIGURED. Writing in an input mode returns
WRONG_MODE. Closing the connection does not release the resource.

## analog_gpio

Application identity: AnalogGPIO, version 1.0.0.

| Resource | Provider | Operations |
|---|---|---|
| pot | Nano A0 | ADC read (0–1023) |
| led | Nano D3 | PWM output (0–255) |

Use a potentiometer (for example 10 kΩ) between Nano 5 V and GND,
with its wiper connected to A0. Connect a series resistor (for example
330 Ω) and LED from D3 to GND, with the LED anode toward D3. The built-in
LED on D13 is not PWM-capable on the classic Nano. Do not connect a
potentiometer wiper to a voltage outside the board's supply rails.

The sketch configures its fixed-function pins and initializes the PWM
output to zero. The client samples the ADC and scales the result to a
PWM duty value; there is no need to issue a mode command.

```python
from time import sleep
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="AnalogGPIO",
               expected_appver="1.0.0") as bridge:
    arduino = bridge.arduino
    level = arduino.analogRead("pot")
    print(level)
    arduino.analogWrite("led", level * 255 // 1023)
    sleep(1)
    arduino.analogWrite("led", 0)
```

The reading is a normalized ADC count, not a voltage, and the write
sets PWM duty rather than a true analogue output voltage. The last
output is retained until changed by the sketch or host; closing the
connection alone does not switch it off.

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

## custom_service

Application identity: CounterDemo, version 1.0.0.

The sketch registers custom SMP group 256 with the contract name
org.example.counter, version 1.0. The service operates on a
sketch-owned 16-bit unsigned counter; no GPIO wiring is required.

| Command | Operation | Arguments | Result |
|---:|---|---|---|
| 0 | READ | None | value: current counter |
| 1 | WRITE | value: unsigned integer 0–65535 | None |

Invalid field counts or types return standard management error 3;
values above 65535 return service error 1. The dispatcher checks the
declared command and operation before invoking the callback.

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="CounterDemo",
               expected_appver="1.0.0") as bridge:
    counter = bridge.service("org.example.counter", major=1, group=256)
    counter.write(1, {"value": 42})
    print(counter.read(0)["value"])  # 42
```

Unlike named methods, custom services use explicit numeric command
IDs. The client discovers the service contract and version but must
already know the commands and field schemas. See
[Custom SMP services](SERVICES.md).

## Paired RPC example

The [RPC example in PyPinBridge](https://github.com/topquark22/PyPinBridge/tree/main/examples/rpc)
contains both the Arduino sketch and its Python client. It demonstrates
calling a single sketch-defined C++ function with two arguments and
receiving its return value in the same RPC transaction. No GPIO wiring
is required. Upload the paired RpcDemo sketch, then use the dedicated
RPC interface from PyPinBridge 1.1.0:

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

For basic_gpio, add --sketch basic_gpio (or --sketch basic_gpio_legacy
for the earlier sketch). Add --check-input to exercise
switch/button press and release in both numbering modes. See
[PyPinBridge's RPi.GPIO guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/RPI_GPIO.md)
for supported operations, configuration and cleanup semantics.

See [Testing](TESTING.md) for compilation and regression checks.
