---
title: "Configuration"
permalink: /manual/configuration/
section: manual
---

Configuration has two independent sides. The host must know how to reach the correct sketch; the sketch must declare exactly what it exposes and allocate enough memory for the intended application.

For a small program you can specify everything in Python. For a reusable installation, store settings in TOML and leave physical wiring and sketch-specific behavior on the controller.

## Host configuration

### Direct constructor arguments

The port is required; no default port or automatic controller selection exists. The smallest native-client configuration is:

```python
from pypinbridge import PinBridge

bridge = PinBridge(port="/dev/ttyUSB0",
                   expected_app="Minimal",
                   expected_appver="1.0.0")
with bridge:
    print(bridge.application_info)
```

Substitute the actual serial port. Constructing a client validates local configuration but does not open serial. The context manager or `connect()` opens it. Explicitly identifying a known application is strongly recommended before issuing mutations.

### A configuration file

Save this complete file as `minimal.toml` in your working directory. It describes the Minimal sketch; the two GPIO mappings are needed only when using the RPi.GPIO compatibility facade, but may be retained for a mixed-interface application.

```toml
[connection]
port = "/dev/ttyUSB0"
baudrate = 115200

[device]
app = "Minimal"
appver = "1.0.0"

[gpio.bcm_to_resource."17"]
name = "switch"
kind = "fixed-input"
pull = "up"
cleanup = "local-only"

[gpio.bcm_to_resource."18"]
name = "led"
kind = "fixed-output"
cleanup = "local-only"
```

The three permitted top-level tables are `connection`, `device` and `gpio`. Unknown keys are configuration errors rather than silently ignored settings. Edit the port and use this file only against its intended sketch.

```python
from pypinbridge import PinBridge

with PinBridge(config="minimal.toml") as bridge:
    print(bridge.application_info)
    print(bridge.settings.port)
    print(bridge.gpio.read("switch"))
```

For an application using only named GPIO or custom services you can omit the gpio table. The device table may be omitted when application confirmation is not required or is performed separately, but a mapping and named-method invocation require explicit identity confirmation.

### Environment-selected configuration

If you want to deploy the same Python program on two hosts without changing its code, select a configuration file before starting it.

In bash:

```sh
export PYPINBRIDGE_CONFIG="$PWD/minimal.toml"
python my_application.py
```

In PowerShell:

```powershell
$env:PYPINBRIDGE_CONFIG = "$PWD\minimal.toml"
python my_application.py
```

Then the program can construct `PinBridge()` without a port, or the module-level facade can connect on its first setup call. Use your actual virtual environment interpreter. The environment variable contains a file path; avoid dumping the entire process environment when diagnosing configuration.

### Precedence

From highest to lowest precedence:

1. Explicit non-None constructor arguments, such as `port="COM6"`.
2. The chosen configuration file: an explicit `config` argument selects it in preference to `PYPINBRIDGE_CONFIG`.
3. Default values for unspecified settings.

A constructor-supplied `mapping` **replaces** the whole file mapping. It is not merged. Both the name and version in the application identity must be supplied together; the port must come from one of the first two sources.

## Connection settings

All durations below are in seconds. They are constructor keywords and TOML connection fields; the validated values are available as the immutable `bridge.settings` record.

| Setting | Default | Interpretation |
|---|---|---|
| `port` | Required | Nonempty actual serial port name |
| `baudrate` | 115200 | Positive integer; must match firmware, which currently accepts only 115200 |
| `request_timeout` | 0.5 | Positive finite per-transaction timeout |
| `startup_timeout` | 5.0 | Positive finite startup budget |
| `discovery_timeout` | 10.0 | Positive finite discovery budget |
| `boot_delay` | 2.0 | Nonnegative finite wait after opening; less than startup_timeout |
| `max_packet_size` | 4096 | Host validation limit, 64–65533 bytes |
| `max_groups` | 256 | Discovery limit, 3–65535 |
| `max_resources` | 255 | GPIO catalogue limit, 1–255 |
| `max_methods` | 255 | Method catalogue limit, 1–255 |

For example, if a board genuinely requires a longer bootloader delay:

```python
from pypinbridge import PinBridge

with PinBridge(port="COM6",
               expected_app="Minimal", expected_appver="1.0.0",
               boot_delay=3.0, startup_timeout=8.0) as bridge:
    print(bridge.application_info)
```

Changing a timeout does not fix a wrong port, malformed protocol, blocking sketch or incompatible contract. Increase the request timeout only if a documented application operation genuinely needs it, and see [Communication]({{ '/manual/communication/' | relative_url }}) for session behavior.

The maximum packet size and catalogue limits are host-side guards, not requests for the board to allocate that much memory. Inspect `bridge.capacity` after connection to obtain actual effective limits.

Three additional constructor-only options are `discover_gpio` and `discover_methods` (both default True), which allow optional catalogues to be deferred until first use, and `transport_factory`, an injectable transport for advanced integration/testing. A configured mapping still forces GPIO discovery. These options are not TOML fields.

## Application identity and service contracts

Use separate identifiers for the firmware library, host library, sketch application and service contracts. See the [versioning policy]({{ '/introduction/versioning/' | relative_url }}).

In firmware, the sketch defines its identity before starting:

```cpp
// Inside setup(), before registration and begin():
bool ok = bridge.setApplicationInfo("Minimal", "1.0.0");
```

The client checks `expected_app` and `expected_appver` exactly. The corresponding TOML settings are `device.app` and `device.appver`. If you are exploring a controller without a configured mapping, you can first inspect its metadata and then confirm an identity you actually know:

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0") as bridge:
    print(bridge.application_info)
    bridge.expect_application("ThresholdDemo", "1.0.0")
    print(bridge.call("getThreshold"))
```

This example is specifically for the named_methods sketch, not Minimal. Do not derive the expected identity automatically from whatever the connected device happens to report. A configured mapping's expected identity cannot be changed with this call. The same rules apply to the RPC interface, whose `app` and `appver` keywords are aliases for the expected identity.

The built-in GPIO, metadata and named-method contracts have independent major/minor versions. Custom service lookup uses its own contract name, exact major and minimum minor. A firmware version string is informational and does not by itself validate the application schema.

If a sketch does not declare its own identity, the default is PinBridge and the library version. A firmware upgrade can therefore change that identity without changing its wire contract. Prefer stable explicit sketch identities.

## Resource mappings

A BCM key is a logical number from 0 through 27; a BOARD number is translated to a BCM key by the facade. Each mapped resource name must be unique and match the registered name exactly.

| Mapping kind | Requirements | Pull configuration |
|---|---|---|
| `fixed-input` | Already configured by the sketch; digital READ capability | Required: `off` or `up` |
| `fixed-output` | Already configured by the sketch; digital WRITE capability | Omit pull |
| `configurable` | Appropriate MODE and digital capability for requested direction | Omit; selected at setup |

`cleanup = "local-only"` discards host binding state; `cleanup = "release"` requests the resource's explicit RELEASE callback, which must be supported. Neither infers a safe electrical state. A fixed resource does not need a MODE callback. The host cannot verify actual hardware wiring simply by discovering the declared resource.

For programmatic composition, the mapping equivalent of the TOML file is:

```python
from pypinbridge import MappingEntry, PinBridge

bridge = PinBridge(
    port="/dev/ttyUSB0",
    expected_app="Minimal", expected_appver="1.0.0",
    mapping={
        17: MappingEntry(name="switch", kind="fixed-input",
                         pull="up", cleanup="local-only"),
        18: MappingEntry(name="led", kind="fixed-output",
                         cleanup="local-only"),
    },
)
```

The bridge stores the mapping as read-only configuration. Use the [Raspberry Pi integration chapter]({{ '/manual/raspberry-pi/' | relative_url }}) for how the facade establishes bindings and interprets calls.

## Firmware configuration and lifecycle

A standard sketch uses one `PinBridge` instance with the default Serial transport. Configure pin modes and application objects yourself, supply descriptors that remain alive for the duration of registration, set the application metadata and check registration results before calling `begin()`.

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

void setup() {
  ready = bridge.setApplicationInfo("MySketch", "1.0.0")
       && bridge.begin();
}

void loop() {
  // Do local application work here.
  if (ready) {
    bridge.update();
  }
}
```

This complete management-only sketch has no GPIO or named methods registered. It is useful as the simplest valid server, not as a replacement for Minimal's LED example.

Registration must take place before the server is active. It borrows descriptors, names and context pointers rather than copying them; make descriptors static and keep application objects long-lived. Do not register a temporary ResourceBuilder result directly or a descriptor local to setup(). Registration failure does not undo earlier registrations. If initialization fails, select a local diagnostic or safe-state policy rather than starting a partial interface.

`end()` stops the transport and clears protocol/session state; it does not remove the registrations or release hardware. Never call it from a handler to interrupt a request. A later `begin()` reuses the registrations.

## Build-time capacities and memory

The classic Nano has 2 KiB SRAM. Capacity decisions affect the complete application, not only the amount of source code. PinBridge allocates fixed registry and packet storage.

| Build macro | Default | Purpose |
|---|---:|---|
| PINBRIDGE_RESOURCE_CAPACITY | 8 | Registered GPIO resources (1–255) |
| PINBRIDGE_METHOD_CAPACITY | 10 | Named methods (1–255) |
| PINBRIDGE_NO_DEFAULT_TRANSPORT | Undefined | Presence disables the default constructor and default Arduino Serial transport |

These definitions change object layout or compiled implementation and must be consistent across **all translation units**, not simply defined at the top of the .ino file. Zero resource or method capacity is not accepted; register none if not needed. Each AVR method entry consumes six bytes of static SRAM. Increasing a registry requires a fresh build and memory assessment.

For example, to compile Minimal from the PinBridge repository root with two resource slots and one method slot (choose the correct processor for your board):

```sh
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 \
  --build-property "build.extra_flags=-DPINBRIDGE_RESOURCE_CAPACITY=2 -DPINBRIDGE_METHOD_CAPACITY=1" \
  examples/minimal
```

The shipped defaults are appropriate for ordinary examples. TinyCBOR-Embedded has independent profile and feature settings; on the classic Nano retain AUTO/MINIMAL unless your own application genuinely needs more. Enabling dependency features does not expand PinBridge's supported CBOR schema.

Some firmware limits are fixed in the current release: four custom services, 128-byte decoded request and response buffers, a 120-byte maximum CBOR payload including overhead, an eight-byte session token, and one outstanding transaction. The effective host request limit on the reference setup is normally 124 bytes including the SMP header. See [Communication]({{ '/manual/communication/' | relative_url }}) and [Custom services]({{ '/manual/custom-services/' | relative_url }}) for payload budgeting.

Review actual flash and static SRAM build output. The reported remaining bytes are **not** a worst-case stack measurement. Account for serial buffers, application objects, descriptor storage, temporary buffers, call depth and interrupts. Keep handlers short and avoid large allocations on the Nano; call `update()` frequently. The detailed [firmware configuration reference](https://github.com/topquark22/PinBridge/blob/main/docs/CONFIGURATION.md) and [validation record](https://github.com/topquark22/PinBridge/blob/main/docs/VALIDATION.md) give current limits and the scope of measured results.

## Python dependencies

The package pins its reference runtime dependencies, which pip installs automatically:

| Package | Reference version |
|---|---|
| smpclient | 7.5.0 |
| smp | 4.3.0 |
| cbor2 | 6.3.0 |
| pydantic | 2.13.4 |
| pyserial | 3.5 |

Use the package's [pyproject.toml](https://github.com/topquark22/PyPinBridge/blob/main/pyproject.toml) as the authoritative declaration rather than independently upgrading protocol dependencies in a qualified configuration.

For a connected application's exact setting and error semantics, consult the [Python configuration reference](https://github.com/topquark22/PyPinBridge/blob/main/docs/CONFIGURATION.md) and the next chapter on [Communication]({{ '/manual/communication/' | relative_url }}).
