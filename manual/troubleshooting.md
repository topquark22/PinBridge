---
title: "Troubleshooting"
permalink: /manual/troubleshooting/
section: manual
---

Diagnose the simplest failing layer first: firmware build, physical link, Python installation, protocol startup, application identity, registered capabilities and finally the callback's behavior. Avoid changing several settings at once or suppressing useful validation errors.

Start with a known bench sketch such as Minimal, with external actuators disconnected. Work through the checks below before testing a more complex application. If a failure occurs while controlling equipment, follow your independent hardware and application safety procedures first; communication cannot prove the physical state.

## Quick diagnosis

| Symptom | First check |
|---|---|
| Compiler cannot find TinyCBOR headers | Verify the distinct TinyCBOR-Embedded package and directory layout |
| Sketch uploads but seems silent | Expected: no ASCII greeting; close Serial Monitor |
| Python import fails | Correct interpreter and environment |
| Port not found or access denied | USB data link, real port, permission, exclusive ownership |
| SMP echo times out | Correct server sketch, baud, boot delay and update() |
| Application or contract mismatch | Verify uploaded sketch identity and service versions |
| Resource/method not found | Exact registered name and advertised group/capability |
| MODE rejected | Fixed resources do not implement MODE; inspect capabilities |
| Output acknowledged but unchanged | Verify provider code, local state, wiring and actual physical indicator |
| Stale handle or NO_SESSION | Stop, explicitly recover and acquire fresh handles |
| Output stays on after close | Close does not issue a release or write |
| Intermittent failure under load | Sketch scheduling, packet budget and actual AVR memory margin |

## Build and upload

### TinyCBOR-Embedded or export header missing

PinBridge 1.1.0 and later require the packaged TinyCBOR-Embedded library, not the older fork or a manually staged upstream TinyCBOR tree. Check the [installation layout]({{ '/manual/installation/' | relative_url }}): each library's `library.properties` and `src/` directories should be directly under its installed directory. Verify the dependency contains src/TinyCBOREmbedded.h.

Move duplicates or the old fork out of the Arduino libraries search directory; examine only the relevant library-selection lines in the IDE compilation output. Logs can contain private paths, build secrets or other sensitive values; redact those before sharing.

Do not copy a random version of tinycbor-export.h into the project, generate it manually, set old staging flags such as CBOR_EXTERNAL_CFG, or mix differing TinyCBOR configuration settings across compilation units. Build both libraries with consistent settings. GPIOUtils.h is needed only by the basic_gpio Debounce sketch; install [GPIOUtils](https://github.com/topquark22/GPIOUtils) for that example, or start with Minimal.

### Registration or begin fails

The Arduino setup and registration APIs return bool. Check every result before begin(), rather than treating the absence of a compiler error as successful runtime initialization.

Common causes: duplicate/invalid resource or method names, a dead or invalid descriptor, incorrect resource mode mask, null or invalid handler, duplicate custom group or command, too few registry entries, registration while active, application metadata exceeding allowed byte length, or begin called with unsupported baud/transport failure.

If debugging a sketch that does not start, use a separate debug channel or a local indicator. Debug prints on the protocol Serial port corrupt the framed stream. The included examples deliberately skip update if initialization failed.

### Upload or serial problems

Use a known data-capable cable, select the correct Nano board and processor/bootloader (including Old Bootloader if actually required), and close other serial applications when uploading. The Nano foundation test sketch prints diagnostic PASS/FAIL and is not a PinBridge protocol server; upload the actual server example when testing PyPinBridge.

Check the compile report and memory budget, especially after adding peripheral libraries to a classic Nano. See [Configuration]({{ '/manual/configuration/' | relative_url }}) for consistent registry capacity flags and fixed buffers.

## Python environment

### ModuleNotFoundError or mismatched version

Make sure installation and execution use the same Python interpreter. In the activated virtual environment, or using its executable directly:

```sh
python --version
python -c "import pypinbridge; print(pypinbridge.__version__)"
python -m pip check
```

If the import fails, install the chosen release into that interpreter with `python -m pip install PyPinBridge==1.1.0`. Use `python -m pip` rather than assuming the shell's standalone pip belongs to the correct environment. Editable installations may intentionally import a development checkout; install a released package into a fresh environment if you want to rule that out.

On Windows, a Cygwin SOABI/pydantic-core/maturin unsupported-platform error indicates the unsupported Cygwin Python ABI. Use native Windows CPython. On Raspberry Pi OS, an externally managed system environment is expected; use a venv, not sudo pip or an attempt to install native RPi.GPIO to satisfy this library. The Python runtime dependencies are declared by the PyPinBridge package.

## Serial port and startup

### The port is missing or cannot be opened

1. Unplug/replug the controller and identify the actual port in Arduino IDE, Windows Device Manager or the OS device list. A USB port can be reassigned.
2. Confirm the cable supports data, not merely charging.
3. Close Serial Monitor, Serial Plotter, a previous Python session and any other serial owner.
4. Check the configuration selects that exact port. Avoid simultaneously running several independent PinBridge instances on one port.
5. On Linux check the serial device's permissions and the relevant group membership.

For example, compare common device names on Linux:

```sh
ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

For an identified /dev/ttyUSB0 (substitute yours), use:

```sh
ls -l /dev/ttyUSB0
id -Gn
```

These commands show device permissions and your group names, not passwords. If the device belongs to dialout and your account should have serial access, discuss or make the appropriate group membership change under the OS's administrative policy, then log out and back in. On Raspberry Pi OS commonly this is:

```sh
sudo usermod -aG dialout "$(id -un)"
```

This changes the **current user's** group membership and broadens serial-device access; only perform it on your own authorized system when appropriate. No root process is required to run the normal client.

### Echo or discovery timeout

The production server is intentionally silent until it receives a valid framed request. An empty Serial Monitor is not evidence of a failed sketch; close it before using PyPinBridge.

Check the following, in order:

- The uploaded sketch actually starts the PinBridge server with successful registration and begin().
- The real serial port is selected, with 115200 baud, 8N1 and no flow control.
- No external program, ASCII debug print, CR/LF translation or other data interferes with binary SMP serial framing.
- The board may reset when opening serial; allow a real bootloader delay. Increase boot_delay and startup_timeout together only if needed.
- Loop runs update() frequently, and handlers are nonblocking. A long peripheral operation or a starved UART can cause timeouts despite correct wiring.

The actual reference firmware frame-assembly timeout is 1000 ms from the start marker. Malformed Base64, CRC or lengths may cause a request to be silently discarded. Increasing request_timeout cannot make invalid framing compatible.

## Inspect the actual interface

Before writing, run a diagnostic inspection with the real port:

```python
from pypinbridge import PinBridge, PinBridgeError

try:
    with PinBridge(port="/dev/ttyUSB0") as bridge:
        print("Device:", bridge.device_info)
        print("Sketch:", bridge.application_info)
        print("Capacity:", bridge.capacity)
        for group, info in bridge.services().items():
            print(group, info)
        if 64 in bridge.services():
            print("GPIO:", bridge.gpio.resources())
        print("Methods:", bridge.methods())
except PinBridgeError as exc:
    print(type(exc).__name__, exc)
    raise
```

Use a bench controller of known provenance. This program does not send a GPIO write or invoke an application callback; opening serial may still reset the board. Discovery must be successful before assuming the interface is available.

| Example uploaded | Application identity/version | Important interface |
|---|---|---|
| minimal | Minimal / 1.0.0 | switch, led |
| basic_gpio in 1.2.1 | BasicGPIO / 1.0.0 | button, led |
| basic_gpio from 1.1.0 or 1.2.0 | PinBridge / 1.1.0 | button, led |
| configurable_gpio | ConfigurableGPIO / 1.0.0 | io |
| analog_gpio | AnalogGPIO / 1.0.0 | pot, led |
| named_methods | ThresholdDemo / 1.0.0 | setThreshold, getThreshold |
| rpc | RpcDemo / 1.0.0 | add |
| custom_service | CounterDemo / 1.0.0 | org.example.counter 1.0 |
| led_diagnostic (separate test sketch) | LedDiagnostic / 1.0.0 | diagnostic LED and ledStatus method |

Pay attention to spelling and case. A methods-only sketch lacks GPIO group 64. Group 65's metadata and group 64's GPIO contract majors are 2, named methods major is 1; earlier numeric-pin contracts are incompatible. Inspect the expected identity before deciding which program/configuration to run. Do not remove identity checking or capability validation simply to get an operation through.

Version 1.2.0's firmware metadata reports 1.1.0 due to the known metadata inconsistency; correct this by selecting the appropriate source when 1.2.1 is available rather than inferring contract incompatibility solely from lib. See [Versioning]({{ '/introduction/versioning/' | relative_url }}).

## GPIO and application behavior

### A MODE or READ/WRITE call is rejected

A fixed LED or switch does not need MODE, and does not implement it. Discover the resource's Capability flags. A configured output may be write-only; a fixed input may be read-only. A configurable resource's provider may return NOT_CONFIGURED, WRONG_MODE or BUSY. Perform the documented mode/state transition and test its actual wiring. Do not force a mode simply because Arduino pinMode exists.

A switch with an internal pull-up on D2 reads 1 released and 0 pressed. Test the actual Nano connection, not the Pi header. The Debounce basic_gpio sketch reads stable rather than instantaneous levels; allow the debounce interval and ensure its loop calls button.read().

### An acknowledged LED write has no visible effect

A successful reply establishes that the callback returned success, not independent proof that the hardware changed.

1. Verify the marked **L** LED, rather than power or RX/TX LEDs on the classic Nano.
2. Check resource mapping, active-high/active-low semantics, actual sketch and local provider. If necessary upload Arduino's standard Blink sketch to verify the board, then re-upload the PinBridge server before client testing.
3. Run the included public blink test with a clearly visible five-second on/off interval. See the separate diagnostic sketch below for callback-entry and readback testing.
4. Observe the actual physical LED as well as the returned status or pin readback.

For analog and PWM values, remember counts are normalized ranges 0–1023 and 0–255, not measured volts. Correct pin selection and peripheral configuration are owned by the sketch.

### Named methods or custom services reject calls

Check name spelling, application identity, contract version, declared READ/WRITE operation or numeric command, and the documented field names/types/ranges. Discovery is not schema discovery. Confirm a service's name and version rather than a group number alone. For ThresholdDemo, the setter accepts one integer value 0–1023; getThreshold accepts none.

If a request or response is too large, inspect actual `bridge.capacity`. Minimize parameter/key lengths and flat scalar fields. Explicitly design application-level pages/chunks for large data. Error 7 indicates MESSAGE_SIZE. A reply with reserved or duplicate keys, nested values unsupported by the API, or invalid encoding can produce INVALID (3). A callback might have changed state before result encoding failed.

### Facade reports that setup is required

Use BCM or BOARD and the correct mapping for the application. Fixed directions, pull settings, MODE capabilities and initial values must be valid. After cleanup, reconnect, a native mutation to the same resource, or a named method/custom operation invalidating bindings, perform setup again as appropriate. Full cleanup is required before switching numbering modes; see [Raspberry Pi integration]({{ '/manual/raspberry-pi/' | relative_url }}).

## Exceptions and error codes

All public client errors derive from PinBridgeError. Import the library's ConnectionError explicitly when needed; it differs from Python's built-in exception of that name.

| Exception | Interpretation |
|---|---|
| ConfigurationError | Invalid local configuration/argument or application mismatch |
| UnsupportedOperationError | Unsupported capability, resource, method, service or facade feature |
| ConnectionError | Unavailable connection or stale session-bound handle |
| RequestTimeoutError | Bounded request timeout (subclass of the library ConnectionError) |
| ProtocolError | Invalid reply, token or discovery result |
| ManagementError | Standard SMP error |
| ServiceError | Group-specific service error |
| SessionLostError | NO_SESSION, special ServiceError requiring resynchronization |
| PartialOperationError | Failure in a sequential multi-item operation |

Every PinBridgeError exposes `context` (where available) and `outcome_unknown`, a conservative indicator that the operation's outcome may be uncertain. Remote errors also expose `code` or `rc`, and `symbol` where recognized. ServiceError provides `group` or `error_group`. Interpret a private code with its actual group.

Common standard management codes:

| Code | Symbol | Meaning |
|---:|---|---|
| 3 | INVALID | Malformed request, field/argument or reply |
| 5 | NOT_FOUND | Unknown group/index in management discovery |
| 7 | MESSAGE_SIZE | Result cannot fit the packet |
| 8 | NOT_SUPPORTED | Unsupported group, command or operation |
| 12 | VERSION_TOO_OLD | Unsupported older SMP version |
| 13 | VERSION_TOO_NEW | Unsupported newer SMP version |

GPIO group 64 codes:

| Code | Symbol |
|---:|---|
| 1 | BAD_RESOURCE |
| 3 | UNSUPPORTED |
| 4 | BAD_MODE |
| 5 | BAD_VALUE |
| 6 | NOT_CONFIGURED |
| 7 | WRONG_MODE |
| 8 | FAILED |
| 9 | BUSY |

Group 64 code 2 is reserved. Group 65 code 1 is NO_SESSION even if the original command addressed a different service. Group 66 code 1 is BAD_METHOD; application-defined named-method errors use codes 256–65535. For custom groups >= 256 interpret the application's documented error numbers. A normal remote error does not by itself force resynchronization except NO_SESSION, but does not guarantee absence of side effects. No automatic BUSY retry is performed.

The result of a failed sequential batch is not atomic: PartialOperationError.completed identifies earlier acknowledged items; .failed is the item where processing stopped; .cause is the original error. The failed item's outcome may be unknown. Later items were not attempted, and completed items are not rolled back.

## Recover a failed session

When a transaction times out, is interrupted, receives an invalid response or loses its session, ordinary operations are blocked until the established connection is recovered. A timeout could mean the request never arrived, the operation happened and the reply was lost, or that it arrived too late.

1. Stop sending ordinary requests; protect any affected equipment independently.
2. Observe the exception type, result code, outcome_unknown and connection state, without including sensitive application data in log reports.
3. Decide whether reopening serial is appropriate; a board may reset.
4. Explicitly close/reconnect, allowing startup and fresh discovery and session establishment.
5. Confirm the intended sketch identity/contract and acquire fresh session-bound GPIO, Arduino, RPC and custom service handles. Repeat facade setup.
6. Reconcile the **actual** application and electrical state via appropriate available readbacks or an independent measurement. Only then decide whether a new mutation is necessary.

For example, this program illustrates conservative error reporting against a bench Minimal sketch. It deliberately writes LOW to the LED, never automatically retries a failed write, and on a fault leaves a decision to the application:

```python
from pypinbridge import ConnectionState, PinBridge, PinBridgeError

bridge = PinBridge(port="/dev/ttyUSB0",
                   expected_app="Minimal", expected_appver="1.0.0")
try:
    bridge.connect()
    try:
        bridge.gpio.write("led", 0)
    except PinBridgeError as exc:
        print(type(exc).__name__, exc)
        print("Outcome may be unknown:", exc.outcome_unknown)
        if bridge.state is ConnectionState.NEEDS_RESYNC:
            # Reopen only if appropriate for this known bench device.
            bridge.reconnect()
            print("Reconnected:", bridge.application_info)
            # Reconcile actual state before any further write.
        raise
finally:
    bridge.close()
```

On real equipment, automatic reopen is an application decision with its own reset risks. This example deliberately has no retry after reconnect. Minimal's LED is write-only, so determining its actual output requires observing the LED or using suitable test instrumentation, not attempting unsupported native readback.

An error such as Stale PinBridge service handle means that an object from a previous session was used. Acquire a new service handle, RPC proxy, native/Arduino view and facade setup where relevant. Rediscover and use the documented interface.

### Output does not return to a safe state on close

This is by design. Local-only cleanup clears host bookkeeping, and close does not send a release or write. If the sketch implements release, its behavior is application-specific. Explicitly request and verify the intended physical state while the connection is valid; design independent fail-safe behavior for lost communication, unexpected reset or host failure.

### Linux: state changes when serial closes

A USB serial driver may drop control lines when the port closes (for example HUPCL, hang up on close), potentially resetting a Nano and running sketch initialization again. That can look like a release even though no release was sent. A documented Pi/Nano test observed this distinction.

With every serial client closed, on a non-hazardous bench circuit, check the setting without dumping unrelated configuration:

```sh
stty -F /dev/ttyUSB0 -a | grep -oE -- '-?hupcl'
```

Substitute your actual device. If HUPCL is enabled and you intentionally want to test whether this behavior causes reset, you may temporarily disable it for that device:

```sh
stty -F /dev/ttyUSB0 -hupcl
```

This changes the serial device's control-line behavior. Restore the original setting after testing (if it was enabled, use `stty -F /dev/ttyUSB0 hupcl`). Opening the port may still reset some boards. Do not disable driver behavior or rely on the resulting output persistence as an equipment safety mechanism.

## Native tests, hardware diagnostics and reporting

The [shared validation record](https://github.com/topquark22/PinBridge/blob/main/docs/VALIDATION.md) records historical acceptance by release. Hardware-independent tests cannot prove real wiring or AVR memory margins.

For your specific issue, choose an appropriate test from the matching PyPinBridge release source archive or an explicit development checkout. Use exact sketches and actual ports.

| Test | Purpose |
|---|---|
| tests/blink.py | Verify visible LED with Minimal or the supported example |
| tests/rpi_gpio.py --check-input | Exercise mapped BCM/BOARD blinks and manual switch-input levels using Minimal |
| tests/smpclient/interop.py --discover | Isolate serial framing/discovery using independent SMP client |
| tests/smpclient/led_diagnostic.py | Verify callback entry, requested/pin readback and held output with the separate diagnostic sketch |
| tests/test_client.py | Hardware-independent Python client tests |
| tests/run-native.sh | Linux native controller integration with real C++ and TinyCBOR, mock hardware |

Run from the chosen PyPinBridge source directory using the configured virtual environment. To check Minimal's visible LED with slow, clear blinks:

```sh
python tests/blink.py --port /dev/ttyUSB0 --count 3 --interval 5
```

To inspect independent protocol discovery, follow the [low-level test instructions](https://github.com/topquark22/PyPinBridge/blob/main/tests/smpclient/README.md), including its requirements, then run with the connected PinBridge server:

```sh
python tests/smpclient/interop.py --port /dev/ttyUSB0 --discover
```

If callback behavior is unclear, upload the separate [LedDiagnostic sketch](https://github.com/topquark22/PyPinBridge/blob/main/tests/smpclient/led_diagnostic/led_diagnostic.ino) before running the diagnostic script:

```sh
python tests/smpclient/led_diagnostic.py --port /dev/ttyUSB0 --count 3 --interval 5
```

The low-level diagnostic checks callback count, requested value, immediate and held readbacks and timestamps, but still requires visual verification of the LED. These hardware scripts deliberately drive outputs. Use the appropriate benign bench setup, not an arbitrary unknown controller. See [PyPinBridge testing](https://github.com/topquark22/PyPinBridge/blob/main/docs/TESTING.md) for setup, supported test options and the independent/native runners. The development basic_gpio identity mapping differs from the published older test archive, as noted in the compatibility policy.

### Intermittent behavior under load

Inspect actual AVR flash and static SRAM usage, maximum stack needs, including serial and peripheral state, and the loop/handler scheduling path. Remove large local arrays, unintended recursion, blocking callbacks and unframed logging. Review the memory and scheduling guidance in [Configuration]({{ '/manual/configuration/' | relative_url }}) and [Communication]({{ '/manual/communication/' | relative_url }}). Do not assume historical size figures apply unchanged to an expanded registry or new application.

### Reporting a reproducible issue

Record:

- PinBridge, PyPinBridge, TinyCBOR-Embedded and board/core versions, installed release or exact checkout.
- Host OS and Python version, actual sketch name/version and relevant configuration with private details removed.
- The smallest benign program and circuit that reproduce the issue, expected versus observed behavior, and exact operation.
- Exception type, numeric management or group-specific error codes, connection state, and whether the physical effect was independently verified.
- Relevant test results, including whether independent SMP discovery or the LED diagnostic succeeds.

Use the [PinBridge issues](https://github.com/topquark22/PinBridge/issues) for firmware issues and [PyPinBridge issues](https://github.com/topquark22/PyPinBridge/issues) for client issues. Share only a sanitized reproduction. Do not post access tokens, passwords, private keys, credential files, complete environment dumps, unredacted build logs or sensitive application payloads.

For the full reference, see [firmware troubleshooting](https://github.com/topquark22/PinBridge/blob/main/docs/TROUBLESHOOTING.md), [firmware errors](https://github.com/topquark22/PinBridge/blob/main/docs/ERRORS.md), [client troubleshooting](https://github.com/topquark22/PyPinBridge/blob/main/docs/TROUBLESHOOTING.md) and the [client error API](https://github.com/topquark22/PyPinBridge/blob/main/docs/ERRORS.md).
