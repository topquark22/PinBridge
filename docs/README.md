# PinBridge documentation

PinBridge 0.2.0 is an Arduino C++ library for exposing sketch-defined
resources, methods and application services over USB serial using SMP v2.
The initial hardware target is the classic Arduino Nano (ATmega328P).
Preliminary ESP8266 USB-serial support targets LoLin NodeMCU V3.
The sketch owns the hardware; the host sees only the interface that the
sketch explicitly registers.

## Getting started

- [Installation and first connection](GETTING_STARTED.md)
- [ESP8266 / NodeMCU](ESP8266.md)
- [Included example sketches](EXAMPLES.md)
- [Troubleshooting](TROUBLESHOOTING.md)

## Writing a sketch

- [Arduino C++ API reference](API.md)
- [Named GPIO resources and provider callbacks](GPIO.md)
- [Named application methods](METHODS.md)
- [Custom SMP services and typed payloads](SERVICES.md)
- [Build-time configuration and resource limits](CONFIGURATION.md)

## Integration and development

- [Wire protocol reference](PROTOCOL.md)
- [Error codes and recovery](ERRORS.md)
- [Architecture and execution model](ARCHITECTURE.md)
- [Testing and hardware validation](TESTING.md)

For host-side installation, Python APIs and RPi.GPIO migration, see the
[PyPinBridge documentation](https://github.com/topquark22/PyPinBridge/tree/main/docs).
The Python library runs on the host, not the Arduino.

These documents describe the current implementation, rather than the
original design proposals in [design/](../design/). The
[protocol specification](../design/PROTOCOL.md),
[Arduino API design](../design/ARDUINO_API.md) and
[extension architecture](../design/EXTENSIONS.md) remain useful for design
rationale and planned work. Where a design proposal differs from this
release, the implementation and this documentation take precedence.
