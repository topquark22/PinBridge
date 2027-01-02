---
title: "Terminology"
permalink: /introduction/terminology/
section: introduction
---

The documentation uses the following terms consistently. Several of these refer to different layers of the system; in particular a resource name, method name, service contract and application identity are not interchangeable.

| Term | Definition |
|---|---|
| Application identity | The exact sketch-defined name and version, reported as `app` and `appver` in metadata. |
| Arduino sketch | The firmware application that owns hardware, registers operations and calls the PinBridge library. |
| BCM / BOARD | Raspberry Pi GPIO numbering conventions used by the compatibility facade. They identify mapped channels, not remote physical Arduino pins. |
| Callback / handler | Sketch-provided C++ code executed when PinBridge dispatches a valid operation. |
| Capability | An operation registered for a resource, such as digital read, analog read, digital write, PWM, mode configuration or release. |
| CBOR | Concise Binary Object Representation, the structured binary encoding used for request and reply maps. |
| Client | The host-side software, normally PyPinBridge, that sends requests and interprets responses. |
| Controller | The microcontroller running a PinBridge-enabled sketch. |
| Custom service | An application-defined SMP group with a contract name, version and command set. |
| Discovery | Reading registered services, metadata and optional resource/method catalogues without enumerating arbitrary physical pins. |
| GPIO | General-purpose input/output. In PinBridge it is exposed through explicitly named resources rather than implicit pin numbers. |
| Group / command | Numeric SMP routing identifiers. The group selects the service, and the command selects an operation within that service. |
| Host | The computer running the client and host application. |
| Mapping | A host configuration associating a Pi BCM channel with a named resource and its expected semantics. |
| Metadata | Information describing the device, sketch and service contracts. |
| Method | A sketch-registered callable operation with a name and declared read or write operation. |
| Provider | Sketch code implementing a resource's capabilities. |
| Release | A resource operation registered by the sketch; not a universal electrical reset. The word also refers to a published library version when used in versioning context. |
| Resource | A named logical signal or control exposed by the sketch; may or may not correspond to one physical pin. |
| RPC | Remote procedure call: invoking a named sketch method from the host and receiving a result. |
| Service contract | A named, versioned interface defining a service's commands, fields and semantics. |
| Session | A logical connection context identified by an eight-byte token; not authentication or encryption. |
| SMP | Simple Management Protocol (MCUmgr), the management request/response protocol used by PinBridge. |
| Transport | The ordered byte-stream path carrying serial-framed SMP messages between host and controller. |

See the [architecture chapter]({{ '/introduction/architecture/' | relative_url }}) for how these terms fit together, and the [user manual]({{ '/manual/' | relative_url }}) for their practical use.
