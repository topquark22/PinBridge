# PinBridge

PinBridge is a lightweight Arduino C++ library that turns an embedded controller
into a discoverable service endpoint for a host computer. Its first reference
service is remote GPIO, allowing a Raspberry Pi or another host to use the
digital and analog pins of an external Arduino over a USB serial connection.

The companion Python client, [PyPinBridge](https://github.com/topquark22/PyPinBridge),
is developed separately. The Arduino library is independent of Raspberry Pi
hardware and Python.

## Features

- Digital input and output, analog input, and PWM output.
- Discoverable board profiles, pin capabilities, and versioned services.
- Explicit pin ownership and reservations so that application code and the
  remote GPIO service can share a controller.
- Registration of custom application services with typed request and reply APIs.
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

The Uno R3, Seeed Studio XIAO SAMD21, XIAO MG24, and LoLin NodeMCU ESP8266
are planned portability targets, not currently supported boards.

## Installation

1. Install Arduino IDE and the **Arduino AVR Boards** core.
2. Install this repository as an Arduino library, either by cloning it into
   your sketchbook's `libraries/PinBridge` directory or by installing its ZIP
   using **Sketch > Include Library > Add .ZIP Library**.
3. Install the Arduino-compatible [TinyCBOR v7.1 development branch](https://github.com/topquark22/tinycbor/tree/upgrade-7.1)
   in the same way. Use the `upgrade-7.1` branch of that fork, not an older
   TinyCBOR Arduino package. Its default AUTO configuration selects MINIMAL
   on the classic Nano; no staging script or manual CMake build is needed.
4. Select **Arduino Nano** in the IDE, choose the processor/bootloader and
   serial port appropriate to your board, and compile and upload the example.

Remove duplicate or obsolete TinyCBOR installations to prevent Arduino from
selecting incompatible headers.

## Quick start

The [minimal example](examples/minimal/minimal.ino) creates a dedicated GPIO
controller:

```cpp
#include <PinBridge.h>

PinBridge bridge;

void setup() {
  bridge.begin(115200);
}

void loop() {
  bridge.update();
}
```

Connect the Nano to your host over USB and communicate at 115200 baud (8N1,
no flow control). Call `update()` regularly to service the protocol; it does
not wait for a host to connect.

PinBridge does not use ASCII commands or print a startup banner. Use a compatible
SMP client rather than the Arduino Serial Monitor to send requests. The host
must synchronize, discover the device and establish a logical session before
issuing GPIO or application service requests. Do not share the bridge serial
port with sketch debug output.

To use PinBridge within an existing sketch, reserve application-owned pins and
register any custom services before calling `begin()`. See the Arduino API and
extension documentation below.

## Development status and testing

PinBridge is under active development. The Nano build and native protocol
regression tests have passed, including malformed-input handling. Physical
hardware integration testing with PyPinBridge is still pending.

See [tests/README.md](tests/README.md) for the native tests, Arduino CLI build
scripts, and Nano smoke test.

## Documentation

- [Requirements](design/REQUIREMENTS.md)
- [Protocol specification and GPIO commands](design/PROTOCOL.md)
- [Arduino public API](design/ARDUINO_API.md)
- [Application service architecture](design/EXTENSIONS.md)
- [Board profiles and portability](design/PLATFORMS.md)

## License

[MIT](LICENSE).
