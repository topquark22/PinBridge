# Build-time configuration and resource limits

[Documentation index](README.md)

PinBridge's initial implementation is deliberately small enough to
target the classic Nano with 2 KiB SRAM. Its fixed-capacity arrays
and packet buffers are allocated as part of the library object.
The firmware makes no automatic pin, heap or board-profile allocation.

## PinBridge build flags

| Macro | Default | Effect |
|---|---:|---|
| PINBRIDGE_RESOURCE_CAPACITY | 8 | Number of registered GPIO resources (1–255). |
| PINBRIDGE_METHOD_CAPACITY | 4 | Number of registered named methods (1–255). |
| PINBRIDGE_NO_DEFAULT_TRANSPORT | Undefined | If defined, omits the default constructor and default Arduino Serial transport. |

The maximum accepted capacity value is a type/compile-time limit,
not a recommendation for AVR. Even unused entries cost SRAM.
Reducing capacities can save memory when the application requires
fewer resources. Zero capacity is not accepted; a sketch may simply
register no resources/methods. The default-transport macro is
presence-based, so defining it to 0 also disables the default
transport; leave it undefined to enable it.

These definitions affect the library's class layout or implementation.
The same definitions must be visible to all translation units
including the sketch and the library sources. Defining a macro
only at the top of a sketch is not sufficient and can cause an
incompatible object layout.

On Arduino CLI with the AVR Boards core, for example:

```sh
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 \
  --build-property "build.extra_flags=-DPINBRIDGE_RESOURCE_CAPACITY=2 -DPINBRIDGE_METHOD_CAPACITY=1" \
  examples/minimal
```

Run from the repository root with both Arduino libraries installed.
Use the correct processor option for your board. In Arduino IDE,
the shipped defaults work without extra flags; use a consistent
board/build configuration if overriding them. The current package
does not expose a separate per-installation PinBridge configuration
header.

## Fixed limits in this release

The following values are not public build-time settings.

| Limit | Value |
|---|---:|
| Custom service registrations | 4 |
| Decoded SMP request and response buffers | 128 bytes each |
| SMP header | 8 bytes |
| Maximum CBOR payload | 120 bytes |
| Outstanding requests | 1 |
| Request map/application result entries | 16 including routing fields |
| Resource/method name bytes | 1–24 |
| Application name/version bytes (UTF-8) | 1–24 each |
| Application service contract name (ASCII) | 1–40 bytes |
| CBOR field key length | 1–24 bytes |
| Session token | 8 bytes |
| Receive assembly timeout from start marker | 1000 ms |
| Transmit / receive byte budget per update() | Up to 64 each |
| Maximum completed request per update() | 1 |
| Serial baud | 115200 |

The framework handles both standard read and write requests through
the same cooperative controller. Payload limits include the encoded
session and routing fields. A host library may impose a smaller
effective request limit. Large records need an application-level
chunking contract rather than a larger arbitrary CBOR object.

## TinyCBOR-Embedded configuration

PinBridge depends on the distinct Arduino package
[TinyCBOR-Embedded 1.0.0](https://github.com/topquark22/TinyCBOR-Embedded),
based on upstream TinyCBOR v7.1. It includes the C encoder/parser
via TinyCBOREmbedded.h; the C++ convenience singleton is not needed.
Use the shipped default AUTO profile, which resolves to MINIMAL
on the classic Nano and on ESP8266 with TinyCBOR-Embedded 1.0.0.
The library's default recursion bound is 8 on AVR and 32 on ESP8266.
PinBridge's own request parser rejects nested argument containers
and uses a fixed flat-map index.

The dependency has its own build-time options for optional features,
recursion budgets, heap helpers and C++ wrappers. To change its
installation-local settings, consult the dependency's
[configuration reference](https://github.com/topquark22/TinyCBOR-Embedded/blob/main/design/CONFIGURATION.md)
and src/tinycbor_user_config.h, or use consistent build-wide flags.
Do not mix the old CBOR_EXTERNAL_CFG staging path with Arduino
configuration. PinBridge does not require or add floating-point,
JSON, pretty printing, external I/O or extended validation support.
Enabling those TinyCBOR features alone does not extend PinBridge's
wire/application types.

The PinBridge native controller runner explicitly selects MINIMAL and
recursion budget 8 across the C and C++ compilation. The Arduino
compile runner uses the real packaged dependency without legacy
staging flags.

## Memory and scheduling

The two fixed message buffers account for 256 bytes before the
registries, protocol state, transport, Arduino core, application
state and stack. The registry entry arrays contain borrowed pointers;
descriptors and strings also consume storage according to the
compiler/linker and their declared lifetime. Do not treat the
documented limits as a measured SRAM or stack guarantee.

Review the Arduino compile output for flash and static SRAM usage.
It does not give the maximum runtime stack depth. Include the library,
Arduino serial buffers, all provider objects, temporary storage,
interrupt stack and call paths in a Nano memory budget. Keep callbacks
small and nonblocking. Decrease capacities consistently if needed,
then rebuild and measure the actual application.

At 115200 baud, 8N1, 64 wire bytes occupy roughly 5.6 ms of wire time.
A typical AVR UART receive ring is of that order, so service update()
frequently and avoid long blocking sections. Exact scheduling depends
on the core, transport, callbacks and actual sketch. The byte budget
does not guarantee a hard real-time execution bound. On ESP8266, return
regularly from loop() or yield outside update() to allow the core to
service background work and the watchdog.

See [Architecture](ARCHITECTURE.md) and [Testing](TESTING.md) for
execution and measurement guidance.
