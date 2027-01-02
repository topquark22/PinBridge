# Troubleshooting

[Documentation index](README.md)

## Build and upload

### TinyCBOR headers cannot be found

If the compiler reports that TinyCBOREmbedded.h or tinycbor-export.h
is missing, verify the installation layout from
[Getting started](GETTING_STARTED.md). PinBridge 1.1.0 and later use
TinyCBOR-Embedded package 1.0.0 or a compatible newer release; the original
tinycbor fork or a staged old C core is not the correct dependency.

- Install TinyCBOR-Embedded through Library Manager or use a compatible
  manual installation containing src/TinyCBOREmbedded.h.
- Confirm each library has library.properties and src directly under its
  installed library directory; avoid an extra nested directory.
- Move old or duplicate TinyCBOR libraries outside the sketchbook's
  libraries directory. Check the IDE compilation log for the actual
  library path selected. Do not share unredacted logs containing
  credentials or other sensitive configuration.
- Do not manually generate tinycbor-export.h, copy headers from another
  version, or define CBOR_EXTERNAL_CFG for a normal installed library.
- Do not mix source versions or configuration macros across translation
  units.

If TinyCBOR configuration-specific symbols fail to link, rebuild
the sketch and dependency using consistent build flags and the
packaged headers. See [Configuration](CONFIGURATION.md).

### GPIOUtils.h not found

Only the basic_gpio example needs GPIOUtils. Install
[GPIOUtils](https://github.com/topquark22/GPIOUtils) as a separate
Arduino library, or verify the Minimal sketch instead.

### Registration fails or begin() returns false

Check invalid, duplicate or overlong names, unsupported descriptor
mode masks, null handlers, duplicate service groups/commands and
registry capacity. Configuration and registration are accepted only
while the controller is inactive. begin() requires baud 115200 and
valid application metadata. Check each bool return value; the included
sketches deliberately do not call update() if initialization fails.

For debugging, use a separate debug channel or an appropriate local
indicator. A production PinBridge sketch should not print debugging
messages to its protocol serial port.

### Arduino CLI not recognized in Cygwin

Use the Cygwin Bash helper with the Windows native arduino-cli.exe,
not Arduino IDE.exe or a Windows cmd invocation of the shell script.
Set ARDUINO_CLI to the correct CLI path if the default path is
incorrect. See [Testing](TESTING.md#cygwin-on-windows).

### Serial port absent or upload fails

Verify the Nano is connected using a data-capable USB cable. Unplug
and reconnect the board and check the IDE's Tools > Port list. On
Windows, check Device Manager. On Linux, typical serial devices are
/dev/ttyUSB0 or /dev/ttyACM0; compare the list of those devices before
and after plugging in if needed.

Close any Python client, Serial Monitor, Serial Plotter or other
application holding the port. Select the correct Nano board and
processor/bootloader. Some classic Nano-compatible boards require
ATmega328P (Old Bootloader); this does not change the PinBridge
serial protocol.

## Connection and discovery

### Nothing appears in Serial Monitor

This is expected with a production PinBridge sketch. It sends no
ASCII prompt, greeting or startup banner. It responds only to valid
SMP serial requests. Close Serial Monitor and use PyPinBridge or a
compatible SMP client. The separate Nano foundation test sketch
prints a PASS/FAIL message and is not a protocol server.

### Host cannot open the port

Use the actual port, not an assumed COM3 or /dev/ttyUSB0. Only one
program should own it. On Linux, check the serial device's access
permissions. Ensure the normal user has the appropriate serial group
membership (often dialout) per the OS's instructions; log in again
after changes. No root is required for ordinary client use.

On Windows use native Windows Python rather than Cygwin Python
for PyPinBridge and its Python binary dependencies. Use a venv
on Raspberry Pi OS rather than a system-wide pip installation.
See the client's
[installation guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/GETTING_STARTED.md).

### Echo/discovery times out

Check that the uploaded sketch is a PinBridge server, rather than the
foundation smoke test or unrelated firmware. Confirm the serial port,
115200 baud, 8N1, and that no competing program is sending or reading
data. Some Nano boards reset on opening the USB serial port; allow
the bootloader startup delay before trying to synchronize.

Make sure setup() registered its descriptors and begin() succeeded;
loop() must call update() frequently. Remove serial debug output and
long blocking delays. The receiver discards malformed or oversized
frames; the host must use SMP serial framing and the current
version 2 envelope, not raw SMP or ASCII GPIO commands.

### Wrong application or contract version

Use the appropriate example and verify the metadata identity. Minimal
reports Minimal 1.0.0; basic_gpio reports BasicGPIO 1.0.0 (earlier
sketches use PinBridge 1.1.0); named_methods reports ThresholdDemo 1.0.0.
Group 64 and group 65 use private contract version 2.0; group 66 uses 1.0.
The old numeric-pin GPIO contract is incompatible. Do not remove a
client-side application identity check simply to force an unknown sketch
to accept operations; select the correct sketch or adjust the mapping
to a known contract.

## GPIO and methods

### Resource name not found

Inspect the discovered name/capability catalogue. The Minimal
example exposes switch and led. The GPIOUtils example exposes
button and led. Names are case-sensitive and are not pin numbers
or RPi.GPIO channel numbers. A group with no registered resources
does not advertise the GPIO service. The named_methods example
has no GPIO resource catalogue.

### MODE or RELEASE is unsupported

Fixed resources are initialized by the sketch. Minimal and basic_gpio
do not advertise mode or release callbacks. For a configurable
resource, check the corresponding capability and the provider's
application-level state. Use the proper host Mode enum rather than
Arduino physical-pin mode numbers for a native setup call.
The provider may reject a write because it has not been configured
or is in the wrong mode.

### LED acknowledges a write but does not visibly change

Check the LED marked L on the classic Nano rather than the power
or RX/TX LEDs. Verify the expected sketch and callback; a successful
reply means the callback returned success, not that PinBridge has
measured the physical output. The provider is responsible for
hardware behavior, pin selection and active-high/active-low mapping.

### Switch or debounced button does not change

The sample input uses Nano D2 with the internal pull-up. With no
other circuit connected, a normally open switch to Nano GND gives
HIGH when released and LOW when pressed. Check the connection to
the Nano, not the Raspberry Pi GPIO header. basic_gpio reads the
stable Debounce logic level, so allow the debounce interval and
ensure button.read() runs every loop.

### Named method is not found or rejects an argument

Verify that the sketch registered the exact name and method
operation before begin(). The catalogue advertises names and
operations but not their schemas. Check the documented contract and
the application version (for ThresholdDemo, setThreshold takes one
integer value 0–1023 and getThreshold takes none).

### Reply too large or invalid

The decoded message limit is 128 bytes, including the header and
session/routing fields. Use short keys and bounded scalar results.
Split large data into explicitly designed application-level pages or
chunks. Check that application reply keys are unique and not
reserved; do not emit nested maps or arrays through the typed API.
See [Services](SERVICES.md#payload-limits-and-reserved-keys).

## Runtime communication failure

If a request times out, the host reports NO_SESSION, or a connection
is lost, stop ordinary requests and perform the explicit recovery
procedure in [Errors and recovery](ERRORS.md). Reopening USB serial
can reset the board; it may also leave a previously set output
unchanged. Reconnect, verify identity and refresh discovery before
deciding on new operations.

Never repeat a potentially executed mutation blindly. A missing or
error response is not proof of the physical state. Closing a client
or issuing an explicit RELEASE for a resource with no release
callback does not guarantee a safe electrical state.

## Memory and responsiveness

If symptoms are intermittent under load, inspect the actual AVR
compile output and application SRAM/stack budget. Avoid allocating
large local buffers, logging on the protocol port or blocking on
hardware transactions in callbacks. Reduce registry capacities with
consistent build flags if appropriate. Native test success is not a
guarantee of available Nano stack margin.

Consult [Configuration](CONFIGURATION.md) and [Testing](TESTING.md)
to build and measure your actual sketch. When reporting a problem,
include the library and dependency versions, board/core, sketch,
operation, relevant result code, and a sanitized reproduction.
Do not include access tokens, passwords, private keys or credential
files.
