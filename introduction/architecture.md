---
title: "System architecture"
permalink: /introduction/architecture/
section: introduction
---

PinBridge makes a clear separation between the application interface, the service protocol and the serial transport. A GPIO call, named method call or custom service request ultimately follows the same transport and dispatch path.

## Protocol stack

![Layered architecture: Python application, PyPinBridge API and session, SMP and CBOR over USB serial, firmware dispatcher, sketch handlers, hardware]({{ '/assets/diagrams/protocol-stack.svg' | relative_url }})

| Layer | Responsibility |
|---|---|
| Application interface | Names, capabilities, method arguments/results and custom command semantics. |
| PinBridge private services | Discover metadata, establish a session, enumerate GPIO and methods, and invoke registered operations. |
| SMP and CBOR | Standard management header and request/response convention; structured binary payloads. |
| Serial framing | Packet framing, integrity checking and transport over an ordered byte stream. |

The serial transport and SMP envelope are standard mechanisms. The PinBridge-specific contracts define the application services; they have their own versions independent of the protocol and library releases.

## Service groups

| Group | Purpose | Availability |
|---:|---|---|
| 0 | Standard OS management subset, including echo | Always |
| 10 | Standard enumeration subset | Always |
| 64 | Named GPIO resources | When the sketch registers resources |
| 65 | PinBridge metadata and sessions | Always |
| 66 | Named application methods | When the sketch registers methods |
| 256–65535 | Custom application services | Explicitly registered by the sketch |

The other PinBridge group numbers are reserved; clients should discover the available groups instead of assuming optional services are present.

## Connection and request lifecycle

1. The sketch sets its application identity and registers resources, methods or custom services before calling `begin()`. It services requests by calling `update()` in its main loop.
2. PyPinBridge opens the serial connection, allows the board's startup/reset delay, synchronizes using SMP echo and discovers packet capacity and service contracts.
3. The client reads device and application metadata, establishes a fresh logical session and discovers the required optional catalogues. It checks application identity and mappings where required.
4. An API call encodes a request with the appropriate service, command, operation, arguments and session identifier. The controller validates and dispatches it to the registered callback.
5. The callback performs the operation in the sketch's own context and returns a status or result. The client decodes the reply and returns a Python value or raises an exception.

## Execution and recovery

The firmware is cooperative; callbacks run inside `update()` and should return promptly. The client serializes ordinary operations, and only one transaction may be outstanding at a time. On the classic Nano the decoded SMP packet size is normally 128 bytes including its eight-byte header; the effective request limit with the pinned transport is normally 124 bytes.

The session identifier helps detect stale requests after a new session or restart. It is not a password or authentication mechanism. A lost or invalid acknowledgement does not prove a write was not executed. Recovery is explicit, and closing a connection does not inherently release resources or switch outputs off.

Detailed packet layouts and status codes are in the [implemented wire protocol](https://github.com/topquark22/PinBridge/blob/main/docs/PROTOCOL.md) and [error/recovery reference](https://github.com/topquark22/PinBridge/blob/main/docs/ERRORS.md).
