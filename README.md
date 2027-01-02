# PinBridge

PinBridge is a lightweight Arduino C++ framework for remote procedure calls
(RPC) and discoverable embedded services. It allows a Raspberry Pi or another
host computer to invoke explicitly registered C++ functions and object methods
on a microcontroller, pass typed arguments and receive results over USB serial.

GPIO is one application of this framework, not its defining purpose. A sketch
can expose named digital or analog signals, change configuration parameters,
query application state, trigger an action, or implement an entirely custom
service without exposing any physical pins. The sketch retains control of
its hardware and application logic; PinBridge provides the communication and
dispatch layer.

The companion Python client, [PyPinBridge](https://github.com/topquark22/PyPinBridge),
is developed separately. The Arduino library is independent of Raspberry Pi
hardware and Python.

## Features

- Remote procedure calls to sketch-defined functions or object methods,
  with bounded typed arguments, results and application-specific error codes.
- Up to 10 named RPC methods can be registered per PinBridge instance by
  default (configurable at build time).
- Registration of custom application services with typed request and reply APIs.
- Discoverable methods, versioned services, resource names and supported operations.
- Named digital, analog and PWM resources with explicitly registered callbacks.
- No direct GPIO access or implicit pin configuration by PinBridge; the sketch
  owns and services its hardware (including GPIOUtils objects, if used).
- A cooperative, bounded protocol server that can run alongside the rest of
  an Arduino sketch without an RTOS.
- [MCUmgr Simple Management Protocol (SMP)](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html)
  version 2, using serial framing with Base64 and CRC16, and
  [CBOR](https://www.rfc-editor.org/rfc/rfc8949.html) payloads.
- Logical sessions for detecting stale requests following a reset or reconnect.
  Sessions are not authentication; the serial connection must be trusted.

## Supported hardware

The current implementation targets the **classic Arduino Nano (ATmega328P)**.
It is designed around the Nano's 2 KiB SRAM and a maximum decoded SMP message
size of 128 bytes (including the 8-byte SMP header). Only one transaction may
be outstanding at a time.

The Seeed Studio XIAO SAMD21, XIAO MG24, and LoLin NodeMCU ESP8266
are planned portability targets, not currently supported boards.

## [Online documentation](https://topquark22.github.io/PinBridge)

Includes full user manual, tutorials, and workbooks.

## Installation

1. Install Arduino IDE and the **Arduino AVR Boards** core.
2. Open **Library Manager** (Sketch > Include Library > Manage Libraries),
   search for **PinBridge** by Geoffrey T. Falk, and install the desired
   released version.
3. When prompted, install the required dependency
   [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded)
   (Arduino package version 1.0.0 or a compatible newer release). If it
   is not already installed as a dependency, install it via Library Manager.
   Its default AUTO configuration selects MINIMAL on the classic Nano; no
   staging script or manual CMake build is needed.
4. Select **Arduino Nano** in the IDE, choose the processor/bootloader and
   serial port appropriate to your board, and compile and upload the example.

With Arduino CLI and the AVR core installed, the equivalent library
installation is:

```sh
arduino-cli lib update-index
arduino-cli lib install PinBridge
```

For development checkouts, ZIP installation or versions not yet indexed
by Library Manager, see [Installation and first connection](docs/GETTING_STARTED.md).

Install the companion Python client from
[PyPI](https://pypi.org/project/PyPinBridge/) on the host computer
(Python 3.11 or later), preferably in a virtual environment:

```sh
python -m pip install PyPinBridge
```

## Quick start

### Remote procedure calls (RPC)

The [named methods example](examples/named_methods/named_methods.ino) registers
two methods that read and change the state of a C++ application object on the
Arduino. Once the sketch is uploaded, a Python
program on the host can call them using PyPinBridge:

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    bridge.rpc.setThreshold(value=42)
    print(bridge.rpc.getThreshold()["value"])  # 42
```

Select the actual serial port on your host. The method names, argument and
result fields, and callback implementations are defined by the sketch.
The host discovers registered method names and whether they use the read or
write operation; their argument and result schemas are application contracts.

The keyword-argument RPC interface is available in PyPinBridge 1.1.0.
The published PyPinBridge 1.0.0 release uses the explicit
`bridge.call("setThreshold", {"value": 42})` and
`bridge.call("getThreshold")` forms, which remain supported. See the
[named methods guide](docs/METHODS.md#invoke-from-pypinbridge) for both APIs.

The paired [RPC example](https://github.com/topquark22/PyPinBridge/tree/main/examples/rpc)
in PyPinBridge shows the same pattern with an ordinary C++ function: the
host supplies two integers to an `add` method and receives their sum. For
RPC-only applications, PyPinBridge also provides the `RPC` context manager.
The code executes on the Arduino. More complex contracts can register custom
SMP service groups with their own commands and versioned metadata.

### Named GPIO resources

The [minimal example](examples/minimal/minimal.ino) exposes a switch on D2
and the onboard LED, using sketch-defined callbacks. For a single LED resource,
the essential setup is:

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor led =
  ResourceBuilder("led").write(writeLed).build();

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  ready = bridge.registerResource(led) && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

Keep the completed descriptor in a static or otherwise long-lived object.
**Do not** pass `ResourceBuilder("led").write(writeLed).build()` directly to
`registerResource()`: PinBridge borrows the descriptor, and the temporary
would be destroyed at the end of the statement.

Connect the Nano to your host over USB and communicate at 115200 baud (8N1,
no flow control). Call `update()` regularly to service the protocol; it does
not wait for a host to connect.

PinBridge does not use ASCII commands or print a startup banner. Use a compatible
SMP client rather than the Arduino Serial Monitor to send requests. The host
must synchronize, discover the device and establish a logical session before
issuing resource, named-method or application service requests. Do not share the bridge serial
port with sketch debug output.

Register only the resources and operations that the host is intended to access
before calling `begin()`. A fixed input can expose a cached or debounced value;
the sketch decides its sampling schedule.

The GPIO and metadata private service contracts are now v2.0; old numeric-pin
clients must be updated. Named methods use group 66 (contract v1.0), and the
SMP envelope and session protocol are unchanged. The default fixed registry
capacities are eight resources, ten methods and four custom services. See
the Arduino API for the resource/method build-time capacity overrides.

## Using PinBridge with GPIOUtils

PinBridge is designed to complement [GPIOUtils](https://github.com/topquark22/GPIOUtils),
a toolkit for composable, non-blocking Arduino code. Together with PyPinBridge,
they form three complementary layers:

- **GPIOUtils** handles local signal conditioning, input events, timing and
  output control on the microcontroller.
- **PinBridge** exposes selected signals, application state and operations to
  a host through named resources and remote procedure calls.
- **PyPinBridge** lets a Python application discover and access those resources
  and methods without needing to know the Arduino's pin assignments or
  internal implementation.

For example, the sketch can use Debounce to filter a mechanical switch,
Dejitter or Schmitt to condition an analog signal, or PeriodicTimer and
TimedOutput to manage local timing. A PinBridge callback can return the
processed state rather than a raw pin reading, while a registered method can
request an application action or change a configuration parameter. The
underlying processing and timing remain on the Arduino, even when no host
is connected. They do not depend on the frequency of host requests.

The [basic_gpio example](examples/basic_gpio/basic_gpio.ino) demonstrates this
integration with a debounced button and the built-in LED. Install GPIOUtils
alongside PinBridge to compile this example. The following reduced version
shows how to expose just the debounced input:

```cpp
#include <GPIOUtils.h>
#include <PinBridge.h>

Debounce button(2, INPUT_PULLUP, 25);
PinBridge bridge;
bool ready = false;

static const ResourceDescriptor buttonResource =
  ResourceBuilder("button")
    .read([](void*, bool& value) -> ResourceStatus {
      value = button.stable();
      return ResourceStatus::Ok;
    })
    .build();

void setup() {
  button.begin();
  ready = bridge.registerResource(buttonResource) && bridge.begin();
}

void loop() {
  button.read();
  if (ready) {
    bridge.update();
  }
}
```

GPIOUtils samples the switch on Nano D2 and applies a 25 ms debounce interval
locally. PinBridge exposes the stable logic level as the read-only resource
`button`. From a connected PyPinBridge client, the host simply calls
`bridge.gpio.read("button")` (or `bridge.arduino.digitalRead("button")`).

Both libraries are serviced cooperatively in the sketch's loop, without
requiring an RTOS. GPIOUtils remains optional: PinBridge has no compile-time
dependency on it, and can expose any application-defined callback.

## Development status and testing

PinBridge is under active development. Version 1.1.0 passed native regression,
AVR compilation and physical Nano GPIO, ADC, PWM, RPC, custom-service and
recovery tests; version 1.2.0 was also compiled and tested in Thermon.
The 1.2.1 development native regression suite passes, but AVR and physical
acceptance have not yet been repeated for that version. Worst-case stack
usage remains to be measured.

See the [validation record](docs/VALIDATION.md) for version-specific
results, measured AVR footprints and outstanding tests, and
[tests/README.md](tests/README.md) for the test runners.

## Documentation

- [User and developer documentation](docs/README.md) — installation, examples,
  Arduino API, GPIO providers, methods, services, protocol and testing.
- [Versioning and compatibility](docs/COMPATIBILITY.md) — independent releases,
  service contracts and qualified firmware/client/platform combinations.

Design specifications and rationale:

- [Requirements](design/REQUIREMENTS.md)
- [Protocol specification and resource/method commands](design/PROTOCOL.md)
- [Arduino public API](design/ARDUINO_API.md)
- [Application service architecture](design/EXTENSIONS.md)
- [Platform portability and prior board-profile design](design/PLATFORMS.md)

## License

[MIT](LICENSE).
