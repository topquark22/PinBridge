---
title: "Components"
permalink: /introduction/components/
section: introduction
---

A PinBridge system comprises two applications and a small set of libraries, connected by a serial transport. The firmware and Python client are separate projects and are installed in different environments.

## Controller (Arduino)

| Component | Role |
|---|---|
| Application sketch | Owns the hardware, control logic, resource descriptors, methods and custom service handlers. |
| [PinBridge](https://github.com/topquark22/PinBridge) | Arduino library that implements registry, protocol framing, discovery, sessions and dispatch to the sketch's callbacks. |
| [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded) | CBOR encoding and decoding dependency. Installed alongside PinBridge in the Arduino library environment. |
| Arduino board core | Supplies serial, digital and analog facilities and the build target. |
| Optional application libraries | Libraries such as [GPIOUtils](https://github.com/topquark22/GPIOUtils) or a sensor driver, depending on the sketch. PinBridge itself does not require GPIOUtils. |

The controller continues running its own sketch. The application initializes and manages pins; PinBridge dispatches only requests for registered operations while the sketch calls `update()`.

## Host (computer)

| Component | Role |
|---|---|
| Python application | Implements the host-side user interface, data processing, automation and other application logic. |
| [PyPinBridge](https://github.com/topquark22/PyPinBridge) | Discovers the controller, validates contracts, manages a connection/session and exposes the Python APIs. |
| Python runtime | Python 3.11 or later for the released package. |
| Transport and encoding dependencies | The package declares pinned versions of smpclient, smp, cbor2, pydantic and pyserial; pip installs them automatically. |

PyPinBridge is distributed on [PyPI](https://pypi.org/project/PyPinBridge/). No native RPi.GPIO package or physical host GPIO is required. The RPi.GPIO-compatible interface maps configured Pi channel numbers to named resources of the remote sketch.

## The communication link

The host opens the controller's actual serial port. The two sides exchange serial-framed SMP v2 requests and responses with CBOR payloads. The standard firmware settings are 115200 baud, eight data bits, no parity, one stop bit and no flow control.

PinBridge does not accept ASCII commands; Arduino Serial Monitor is not a substitute for the host client.

## Ownership and responsibility

The sketch owns the physical behavior of an operation. PinBridge handles transport and dispatch; PyPinBridge handles client-side validation and translates API calls into requests. The host must understand the application's resource names, method arguments and result semantics. Neither library can independently verify the wiring or the safety of a physical operation.

See the [system architecture]({{ '/introduction/architecture/' | relative_url }}) for the layers and request lifecycle.
