# PinBridge tests

The first implementation milestone covers the transport/framing layer, SMP
header, application service registry and command routing, session-token state,
and GPIO ownership and Nano backend. The next milestone integrates the
TinyCBOR payload codec and session-aware
dispatcher with the complete public `PinBridge` controller. The existing
`examples/minimal` sketch is the dedicated bridge entry point.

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

## TinyCBOR integration and full controller tests

The dependency is the TinyCBOR 7.1 C core from
[topquark22/tinycbor, upgrade-7.1](https://github.com/topquark22/tinycbor/tree/upgrade-7.1),
tested at revision `81ae068250ba00481f06b75059c0115c4374be0d`.
The Arduino packaging of that fork is still provisional. Do not install or
replace an existing TinyCBOR library simply to run these tests.

Check out that revision in a separate directory. Substitute its path below:

```sh
bash tests/native/run-controller.sh /path/to/tinycbor
```

The runner stages a temporary minimal C core (including generated headers and
AVR baseline configuration), builds the real codec and controller with the
mock Arduino core, and compiles, links and runs the unchanged minimal sketch with the mock core.
It checks full framed requests and replies, metadata, sessions, GPIO,
application callbacks, errors and malformed-input handling. No native test
accesses hardware. Both native runners support `CC` or `CXX` overrides
as appropriate.

The controller uses a flat map with at most 16 fields including `sid`,
printable non-space ASCII keys of 1–24 bytes, definite byte/text strings,
UTF-8 text, integers and booleans. Top-level maps may be definite or
indefinite. Containers as request values, tags and floating-point values
are not part of this development profile. Standard enumeration and error
responses use the required nested CBOR structures. Application service
handlers use the typed request and reply API without TinyCBOR types;
the controller adds and validates the session field.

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
real-hardware capability tests remain outstanding. For the full controller,
run the temporary dependency staging and Arduino CLI
compile from the repository root:

```sh
bash tests/arduino/compile-minimal.sh /path/to/tinycbor
```

The default FQBN is `arduino:avr:nano:cpu=atmega328`; override the
`FQBN` environment variable for a Nano with the old bootloader if required.
The script prints the Arduino CLI build footprint and removes its temporary
dependency and build directory afterwards. It does not upload. To keep the
staged dependency for a manual build or upload, stage it outside the installed
libraries directory:

```sh
bash tests/stage-tinycbor.sh /path/to/tinycbor /path/to/staging/TinyCBOR
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 \
  --library /path/to/staging/TinyCBOR \
  --build-property build.extra_flags=-DCBOR_EXTERNAL_CFG examples/minimal
```

The staged library is not a new distribution of TinyCBOR; it consists of
the selected core files and local build configuration. No source is vendored
in PinBridge. The actual AVR compilation, linker footprint, stack margin,
serial interoperability and hardware tests remain to be performed. The
minimal sketch is silent on startup; a host must send a framed SMP request
(e.g. OS echo) to observe operation. Do not send ASCII test commands.
