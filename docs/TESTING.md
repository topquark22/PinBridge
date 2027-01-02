# Testing and hardware validation

[Documentation index](README.md)

PinBridge has native host regression tests, Arduino compile helpers
and a local Nano smoke sketch. The companion PyPinBridge repository
has independent SMP interoperability and physical hardware tests.
See also the repository's [test runner notes](../tests/README.md).

## Native firmware tests

Run from the PinBridge root on a Linux/Unix-like development machine
with Bash, Python 3, GCC/G++ (or compatible Clang), C99/C++11 and
address/undefined-behaviour sanitizer support:

```sh
bash tests/native/run.sh
```

The foundation runner does not require TinyCBOR. Python independently
generates framing vectors for every decoded packet length from 8 to
128 bytes (121 lengths), plus alternative fragment boundaries. The
test binary checks framing, CRC, headers, transmit backpressure,
corruption, timeout/recovery, registration, routing and session state.

For the full controller, clone the matching TinyCBOR-Embedded 1.0.0
Arduino package separately, then run:

```sh
bash tests/native/run-controller.sh /path/to/TinyCBOR-Embedded
```

The runner stages the actual packaged dependency in a new temporary
directory, builds its C sources with the MINIMAL profile and recursion
budget 8, builds PinBridge against the mock Arduino core and compiles
the Minimal, named_methods, configurable_gpio, analog_gpio and custom_service
example sketches. It links the real
controller and Minimal into the native test executable. It exercises
framed wire transactions, registered GPIO and method behavior,
metadata, sessions, custom services, invalid requests, reply
validation and malformed-input trials. It checks the reported library
version and default application version against library.properties.
No GPIO hardware is accessed.
The native builds can use CC/CXX environment overrides where applicable.

These scripts are intended for a host toolchain with sanitizer
support, not the AVR compiler. A native build can catch many logic
and memory errors, but its integer/pointer sizes and execution
environment are not the Nano's. If LeakSanitizer cannot operate
under a restricted test runner, ASAN_OPTIONS=detect_leaks=0 can be
used for that run; this disables leak detection, not the address
or undefined-behaviour instrumentation.

## Arduino CLI builds

Install the Arduino AVR Boards core and use the exact packaged
TinyCBOR-Embedded dependency. The compilation helper is run with
Bash and uses Arduino CLI, not the graphical Arduino IDE executable:

```sh
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded named_methods
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded configurable_gpio
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded analog_gpio
bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded custom_service
```

These commands select the requested example sketch, stage
the library source and metadata in an isolated temporary directory,
compile with the Nano FQBN and print the build footprint. They do
not upload and clean up the temporary files when finished. The
basic_gpio sketch additionally requires GPIOUtils and can be verified
directly in Arduino IDE.

On Linux the default CLI executable is arduino-cli on PATH. Override
ARDUINO_CLI with its path if necessary. The default FQBN is
arduino:avr:nano:cpu=atmega328; to select the old Nano bootloader:

```sh
FQBN=arduino:avr:nano:cpu=atmega328old \
  bash tests/arduino/compile-minimal.sh /path/to/TinyCBOR-Embedded
```

### Cygwin on Windows

Run the same Bash helper from Cygwin, not Windows cmd. It invokes
the native Windows Arduino CLI executable, converting Cygwin paths
for the Windows tool. If the command is not found on PATH, the
script looks under the default Arduino IDE installation tree.
For a different installation location, set ARDUINO_CLI explicitly,
for example:

```sh
export ARDUINO_CLI="/cygdrive/c/Program Files/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
bash tests/arduino/compile-minimal.sh ../TinyCBOR-Embedded
```

Adjust both paths for your machine. The source path is the dependency
checkout, not its src subdirectory. An Arduino IDE GUI executable
cannot be used in place of arduino-cli.exe.

### Compile in Arduino IDE

Alternatively, install both Arduino libraries in the sketchbook and
verify the appropriate example in the IDE. Select the actual Nano
board/core, processor and port. See [Installation](GETTING_STARTED.md).

## Nano foundation smoke sketch

The internal test sketch is kept under `extras/`, separate from the
user-facing Arduino examples and automated test scripts.

Open
[nano_foundation.ino](../extras/nano_foundation/nano_foundation.ino)
or build from the repository root with both libraries installed:

```sh
arduino-cli compile --fqbn arduino:avr:nano extras/nano_foundation
```

If uploaded to the Nano, this separate local test prints
"PinBridge foundation: PASS" or "PinBridge foundation: FAIL" in
the Serial Monitor at 115200 baud. It tests CRC and registry
properties and does not drive general-purpose GPIO pins. It is
not an SMP protocol server. Close the Serial Monitor and upload
a real example before running host tests.

## Companion client and hardware tests

See [PyPinBridge testing](https://github.com/topquark22/PyPinBridge/blob/main/docs/TESTING.md)
and its independent
[smpclient test notes](https://github.com/topquark22/PyPinBridge/tree/main/tests/smpclient)
for host-side regression and reference interoperability tests.

With the actual Nano running Minimal or basic_gpio, run from the
PyPinBridge checkout:

```sh
python tests/blink.py --port /dev/ttyUSB0
```

Confirm the built-in LED physically blinks. With Minimal running,
the RPi.GPIO compatibility test also verifies the named input
and output mappings in both numbering modes:

```sh
python tests/rpi_gpio.py --port /dev/ttyUSB0 --check-input
```

For basic_gpio specify --sketch basic_gpio. Use a normally open
switch from Nano D2 to Nano GND and follow the prompts; no
Raspberry Pi pin is required. For named_methods, upload that sketch
and run:

```sh
python examples/named_methods/named_methods.py --port /dev/ttyUSB0 --threshold 42
```

Verify the expected sketch identity, catalogue, output/input or
method result as appropriate. Substitute the actual serial port
and use native Python on Windows.

## Validation status and memory measurements

The native suite passed after switching to the TinyCBOR-Embedded
package (121 foundation packet-size vectors, 115 full-controller
wire transactions and 10,000 malformed-input trials). Leak detection
was unavailable in the restricted test environment; address and
undefined-behaviour sanitizer instrumentation remained enabled.
The companion project has reported successful physical Nano
GPIO operation, Raspberry Pi public-client blink and BCM/BOARD
facade blink/input tests. Those results are not a fresh AVR build
or hardware validation of every configuration or of the renamed
dependency package.

For a particular firmware release and sketch, record:

- PinBridge and TinyCBOR-Embedded revisions, Arduino core and compiler.
- Board/processor, build flags and capacity configuration.
- Flash and static SRAM usage reported by the actual AVR build.
- Worst-case stack/memory margin under real provider call paths,
  including interrupt use, RX/TX state and representative malformed
  requests.
- Physical operation, disconnection/recovery and application safe-state
  behavior with the intended client.

Static SRAM figures alone do not establish stack bounds. TinyCBOR's
[AVR correctness and stack analysis](https://github.com/topquark22/TinyCBOR-Embedded/blob/main/design/AVR_CORRECTNESS.md)
is relevant to its codec, but it is not a total application or
PinBridge stack measurement. The final full-controller footprint,
stack margin and post-dependency-migration Nano build should be
revalidated with the actual AVR toolchain and target sketch.
