# PinBridge

PinBridge is a lightweight Arduino C++ library that turns an embedded controller
into a discoverable service endpoint for a host computer. Its first reference
services are named GPIO resources and application methods, allowing a Raspberry
Pi or another host to access explicitly exposed signals and invoke sketch-defined
operations over a USB serial connection.

The companion Python client, [PyPinBridge](https://github.com/topquark22/PyPinBridge),
is developed separately. The Arduino library is independent of Raspberry Pi
hardware and Python.

## Features

- Named digital, analog and PWM resources with explicitly registered callbacks.
- Discoverable resource names, supported operations, methods and versioned services.
- No direct GPIO access or implicit pin configuration by PinBridge; the sketch
  owns and services its hardware (including GPIOUtils objects, if used).
- Named application methods (RPC) with bounded typed arguments and results.
- Registration of custom application services with typed request and reply APIs.
- A cooperative, bounded protocol server that can run alongside the rest of
  an Arduino sketch without an RTOS.
- [MCUmgr Simple Management Protocol (SMP)](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html)
  version 2, using serial framing with Base64 and CRC16, and
  [CBOR](https://www.rfc-editor.org/rfc/rfc8949.html) payloads.
- Logical sessions for detecting stale requests following a reset or reconnect.
  Sessions are not authentication; the serial connection must be trusted.

## Supported hardware

The current implementation targets the **classic Arduino Nano (ATmega328P)**
and includes preliminary USB-serial support for the **LoLin NodeMCU V3
(ESP8266)**. It retains the same maximum decoded SMP message size of 128
bytes (including the 8-byte SMP header) on both architectures. Only one
transaction may be outstanding at a time.

ESP8266 support passes native mock tests; actual Arduino-core compilation
and hardware validation are still pending. See [ESP8266](docs/ESP8266.md).
The Seeed Studio XIAO SAMD21 and XIAO MG24 remain planned portability targets.

## Installation

1. Install Arduino IDE and the **Arduino AVR Boards** core for the Nano,
   or the [ESP8266 Arduino core](docs/ESP8266.md) for NodeMCU.
2. Install this repository as an Arduino library, either by cloning it into
   your sketchbook's `libraries/PinBridge` directory or by installing its ZIP
   using **Sketch > Include Library > Add .ZIP Library**.
3. Install [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded)
   (Arduino package version 1.0.0, based on upstream TinyCBOR v7.1) in the
   same way, in your sketchbook's `libraries/TinyCBOR-Embedded` directory.
   PinBridge declares this exact version in `library.properties`. Until the
   dependency is available in Arduino Library Manager, install it manually.
   Its default AUTO configuration selects MINIMAL on the classic Nano; no
   staging script or manual CMake build is needed.
4. Select **Arduino Nano** or **NodeMCU 1.0 (ESP-12E Module)** in the IDE,
   choose the appropriate board settings and serial port, and compile and
   upload the example.

Remove duplicate or obsolete TinyCBOR installations to prevent conflicting
headers and symbols.

## Quick start

The [minimal example](examples/minimal/minimal.ino) exposes a switch on D2
and the onboard LED, using sketch-defined callbacks. The complete example
handles both Nano and NodeMCU pin numbering and LED polarity. For a single
LED resource on the Nano, the essential setup is:

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor led = {
  "led", 0, nullptr, nullptr, writeLed, nullptr, nullptr, nullptr
};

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

Connect the board to your host over USB and communicate at 115200 baud (8N1,
no flow control). Call `update()` regularly to service the protocol; it does
not wait for a host to connect.

PinBridge does not use ASCII commands or print a startup banner. Use a compatible
SMP client rather than the Arduino Serial Monitor to send requests. The host
must synchronize, discover the device and establish a logical session before
issuing resource, named-method or application service requests. Do not share the bridge serial
port with sketch debug output.

Register only the resources and operations that the host is intended to access
before calling `begin()`. A fixed input can expose a cached or debounced value;
the sketch decides its sampling schedule. The [named methods example](examples/named_methods/named_methods.ino)
shows how to register "setThreshold" and "getThreshold" for an application
object, without exposing any GPIO. Custom SMP services remain available for
more elaborate contracts.

The GPIO and metadata private service contracts are now v2.0; old numeric-pin
clients must be updated. Named methods use group 66 (contract v1.0), and the
SMP envelope and session protocol are unchanged. The default fixed registry
capacities are eight resources, four methods and four custom services. See
the Arduino API for the resource/method build-time capacity overrides.

## Development status and testing

PinBridge is under active development. The revised architecture passes native
framing, registry and full-controller regression tests, including malformed
input handling, with TinyCBOR-Embedded. Physical Nano GPIO operation and
Raspberry Pi client blink and input tests have been reported by the companion
PyPinBridge project. A fresh Nano build after the dependency migration,
full-controller linker footprint and worst-case stack usage remain to be
verified. The ESP8266-targeted native controller tests also pass; see the
[ESP8266 validation procedure](docs/ESP8266.md) for on-device testing.

See [tests/README.md](tests/README.md) for the native tests, Arduino CLI build
scripts, and Nano smoke test.

## Documentation

- [User and developer documentation](docs/README.md) — installation, examples,
  Arduino API, GPIO providers, methods, services, protocol and testing.

Design specifications and rationale:

- [Requirements](design/REQUIREMENTS.md)
- [Protocol specification and resource/method commands](design/PROTOCOL.md)
- [Arduino public API](design/ARDUINO_API.md)
- [Application service architecture](design/EXTENSIONS.md)
- [Platform portability and prior board-profile design](design/PLATFORMS.md)

## License

[MIT](LICENSE).
