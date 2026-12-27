# PinBridge tests

The first implementation milestone covers the transport/framing layer, SMP
header, application service registry and command routing, session-token state,
and GPIO ownership and Nano backend. The CBOR payload/session/dispatcher integration and complete public
`PinBridge` controller are not implemented yet. The existing examples/minimal sketch remains the intended server entry point;
it cannot compile until the complete PinBridge controller has been added.

## Native tests

From the repository root, with Python 3 and a C++11-capable GCC or Clang:

```sh
bash tests/native/run.sh
```

The native test uses a mock Arduino core and builds the same Nano backend
source with the target-selection macros. Python independently generates SMP
serial fixtures (Base64, CRC-16/XMODEM and length prefix) for every decoded
packet size from 8 to 128 bytes and for alternative fragment boundaries.
The tests exercise incremental reception, transmit backpressure, corruption,
timeout and recovery, SMP header validation, registry and routing validation, session lifecycle and GPIO
ownership without connecting any hardware. The runner uses address and
undefined-behaviour sanitizers. Mock tests are not an AVR compilation or
on-device validation.

## Classic Nano compilation/smoke test

With the Arduino AVR board core installed and the PinBridge repository
within your Arduino libraries directory:

```sh
arduino-cli compile --fqbn arduino:avr:nano tests/arduino/nano_foundation
```

Alternatively, open the `nano_foundation.ino` sketch in Arduino IDE or VS Code
and select the classic ATmega328P Nano. Use the processor/bootloader option
appropriate for your board when uploading. The sketch prints a single
PASS/FAIL result on the serial port at 115200 baud. It checks profile,
reservation and CRC logic and does not drive any general-purpose GPIO pin.

This smoke test has not yet been compiled or uploaded on the real AVR toolchain
during the first implementation milestone. The design's memory budget and
real-hardware capability tests remain outstanding. The complete controller
will require a separately qualified TinyCBOR dependency before integration.
