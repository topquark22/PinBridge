# PinBridge tests

The native tests cover transport/framing, SMP headers, bounded resource, method
and application service registries, command routing, session-token state, and
the full TinyCBOR-backed controller. The `examples/minimal` sketch exposes
a fixed switch and LED; `examples/named_methods` demonstrates application RPC.
The PinBridge library itself does not access GPIO. See the
[validation record](../docs/VALIDATION.md) for recorded test outcomes
and their qualified versions.

## Native tests

From the repository root, with Python 3 and a C++11-capable GCC or Clang:

```sh
bash tests/native/run.sh
```

The native test uses a mock Arduino core and builds the default serial transport
with the Nano target-selection macros. Python independently generates SMP
serial fixtures (Base64, CRC-16/XMODEM and length prefix) for every decoded
packet size from 8 to 128 bytes and for alternative fragment boundaries.
The tests exercise incremental reception, transmit backpressure, corruption,
timeout and recovery, SMP header validation, registry and routing validation, resource/method name and capacity limits,
and session lifecycle without connecting any hardware. The runner uses address and
undefined-behaviour sanitizers. Mock tests are not an AVR compilation or
on-device validation.

## TinyCBOR-Embedded integration and full controller tests

The dependency is [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded),
Arduino package version 1.0.0 (based on upstream TinyCBOR v7.1).
Do not install or replace an existing TinyCBOR library simply to run these tests.

Check out the dependency in a separate directory. Substitute its path below:

```sh
bash tests/native/run-controller.sh /path/to/TinyCBOR-Embedded
```

The runner stages a temporary copy of the packaged library, selects the MINIMAL
profile with recursion budget 8, and builds the real codec and controller with the
mock Arduino core, compiles the minimal, named_methods, configurable_gpio,
analog_gpio and custom_service examples, and links and runs the minimal
sketch with the mock core. It checks full framed requests and replies, metadata,
sessions, resource and named method discovery, dispatch, application callback
errors, reserved fields, and malformed-input handling. The tests reject any
direct GPIO call outside explicit example code. No native test
accesses hardware. Both native runners support `CC` or `CXX` overrides
as appropriate.

The controller uses a flat map with at most 16 fields including `sid`,
printable non-space ASCII keys of 1–24 bytes, definite byte/text strings,
UTF-8 text, integers and booleans. Top-level maps may be definite or
indefinite. Containers as request values, tags and floating-point values
are not part of this development profile. Standard enumeration and error
responses use the required nested CBOR structures. Application service
handlers use the typed request and reply API without TinyCBOR types;
the controller adds and validates the session field. Named method handlers see
only their arguments: the dispatcher also hides the method name and reserves
it in method results.

## Classic Nano compilation/smoke test

With the Arduino AVR board core installed and the PinBridge repository
within your Arduino libraries directory:

```sh
arduino-cli compile --fqbn arduino:avr:nano extras/nano_foundation
```

Alternatively, open the [nano_foundation.ino](../extras/nano_foundation/nano_foundation.ino)
sketch in Arduino IDE or VS Code
and select the classic ATmega328P Nano. Use the processor/bootloader option
appropriate for your board when uploading. The sketch prints a single
PASS/FAIL result on the serial port at 115200 baud. It checks named registry registration/discovery and CRC logic and does not drive
any general-purpose GPIO pin.

The foundation sketch compiled and passed on a physical Nano during
1.1.0 acceptance. The detailed stack budget remains to be measured;
repeat AVR and physical tests for new firmware releases. For the full
controller, run the temporary dependency staging and Arduino CLI
compile from the repository root:

```sh
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded named_methods
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded configurable_gpio
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded analog_gpio
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded custom_service
```

The default FQBN is `arduino:avr:nano:cpu=atmega328`; override the
`FQBN` environment variable for a Nano with the old bootloader if required.
The script prints the Arduino CLI build footprint and removes its temporary
dependency and build directory afterwards. It does not upload. To keep the
staged dependency for a manual build or upload, stage it outside the installed
libraries directory:

```sh
bash tests/stage-tinycbor.sh /path/to/TinyCBOR-Embedded /path/to/staging/TinyCBOR-Embedded
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 \
  --library /path/to/staging/TinyCBOR-Embedded \
  examples/minimal
```

The staged library is an unmodified copy of the TinyCBOR-Embedded Arduino
package source and metadata. No source is vendored in PinBridge. The
1.1.0 AVR footprints and hardware/serial results are recorded in the
[validation record](../docs/VALIDATION.md); repeat the applicable tests
for a new release, including measurement of stack margin. The
minimal sketch initializes its explicitly registered resources and is silent on startup; a host must send a framed SMP request
(e.g. OS echo) to observe operation. Do not send ASCII test commands.
