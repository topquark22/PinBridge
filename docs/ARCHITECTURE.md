# Architecture and execution model

[Documentation index](README.md)

PinBridge is a cooperative service controller, not a universal GPIO
driver. The controller is independent of the hardware semantics of
registered operations. The sketch supplies the meaning and lifetime
of GPIO resources, named methods and custom services. The host needs
to know only the exposed names and versioned contracts.

## Layers

```text
Host application (PyPinBridge or another SMP client)
                           |
                 USB / ordered serial stream
                           |
                   PinBridgeTransport
                           |
              SMP receiver and transmitter
                 (Base64, CRC, fragments)
                           |
                    SMP header / dispatcher
                           |
             Bounded CBOR map / session check
                           |
            +--------------+----------------+
            |              |                |
       Standard and   Named resource   Application methods
       metadata       callbacks        and service handlers
            |              |                |
            |              +----------------+
            |                       |
            |                Sketch-owned state
            |                and hardware drivers
```

The default transport wraps Arduino Serial. An application can inject
an ordered byte transport through the public constructor, but framing,
packet limits and session semantics remain unchanged.

## Source organization

| Source | Responsibility |
|---|---|
| [PinBridge.h](../src/PinBridge.h), [PinBridge.cpp](../src/PinBridge.cpp) | Public lifecycle, registrations, dispatch flow and built-in commands |
| [PinBridgeTransport.h](../src/PinBridgeTransport.h) | Nonblocking ordered byte interface |
| [PinBridgeResources.h](../src/PinBridgeResources.h) | Resource descriptors, modes and provider status |
| [PinBridgeServices.h](../src/PinBridgeServices.h) | Method/service declarations and typed payload interface |
| [detail/ArduinoSerialTransport.cpp](../src/detail/ArduinoSerialTransport.cpp) | Default Arduino Serial implementation |
| [detail/SmpSerial.cpp](../src/detail/SmpSerial.cpp) | Incremental serial framing, CRC and backpressure |
| [detail/SmpHeader.cpp](../src/detail/SmpHeader.cpp) | Header validation and matching response header |
| [detail/SmpDispatcher.cpp](../src/detail/SmpDispatcher.cpp) | Routing, group enumeration and logical session token |
| [detail/NamedRegistry.cpp](../src/detail/NamedRegistry.cpp) | Resource and method validation, lookup and capability masks |
| [detail/ServiceRegistry.cpp](../src/detail/ServiceRegistry.cpp) | Custom group and command registration/lookup |
| [detail/CborMap.cpp](../src/detail/CborMap.cpp) | Bounded flat-map index and scalar reply construction using TinyCBOR-Embedded |
| [detail/ServicePayload.cpp](../src/detail/ServicePayload.cpp) | Typed handler accessors and reserved-field filtering |

None of the controller or internal source files directly manipulates
GPIO. The examples use Arduino/GPIOUtils operations in their own
provider callbacks or setup/loop code.

## Request processing

Every call to update() first expires a stale partial assembly and
pumps the pending reply (up to 64 wire bytes). If transmission is
still pending, it does not consume a new request. When no reply is
pending, it reads up to 64 available wire bytes and stops after at
most one complete packet. The transport may return earlier due to
lack of input or backpressure.

For a complete packet:

1. Framing, length and CRC have already been checked by the incremental
   receiver. Parse the SMP header and reject unsupported versions,
   operations, groups or commands.
2. Parse the top-level CBOR map using a fixed field index. Reject
   malformed fields, duplicate keys and trailing data.
3. For GPIO, named methods and application services, require a matching
   active session. Reject reserved request fields.
4. Start the response writer, including the session token for
   stateful successes. Validate the built-in command's complete
   request shape and declared capability or method registration.
5. Execute the registered provider or service handler, if needed.
   For custom service/method arguments, the handler validates its own
   documented schema before application side effects.
6. Encode the successful result or a standard/grouped error. Validate
   application result maps for duplicate keys and map bounds. Begin
   incremental transmission of the matching SMP response header and
   payload; subsequent update() calls advance its transmission.

A malformed transport frame may never reach the dispatcher. Errors
before a callback do not execute that callback; application errors
after invocation can have side effects. An oversized or otherwise
invalid reply becomes an error when a response is possible, not a
partial success.

## Buffer ownership

A PinBridge instance owns two 128-byte decoded packet buffers. The
receiver retains only bounded incremental framing state and one
Base64 quartet rather than a separate full encoded packet. The
transmitter references the current response buffer and generates the
serial fragments incrementally. PinBridge does not accept a new
request while that buffer is still in use by transmission.

The CBOR input index tracks field offsets/lengths in the receive
buffer. ServiceRequest exposes borrowed pointers and typed scalar
access; ServiceReply encodes to the separate transmit buffer.
The current request index storage may be reused to validate the
completed application result. Never retain request or reply views
beyond the handler.

Registries store pointers to immutable descriptors and caller-supplied
contexts. The controller does not allocate a tree of CBOR values, copy
descriptors, own peripheral objects, or require a TinyCBOR C++ wrapper.
The application still has to budget its own stack and memory.

## Cooperative scheduling

There is no RTOS, background task or interrupt-level dispatch.
The example's loop() services local providers and then calls update().
A user handler runs in that same call, so any blocking work delays
receiving, transmitting and the application loop. Byte budgets and
message bounds constrain protocol work, but cannot establish the
worst-case execution time or stack usage of arbitrary callbacks.

Use local state machines for operations that take significant time.
A provider may return Busy, or an application contract may define
a start/status/result command sequence. Process asynchronous hardware
events in the sketch and expose the result when requested. Do not
wait synchronously for a future host request.

Only one host transaction may be outstanding, across all groups.
Neither the library nor the protocol implements unsolicited event
notifications, pipelined dispatch, a request queue or a transaction
history. Protect the transport from competing writers and do not
call PinBridge from multiple threads or interrupts.

## Reliability and state

The serial assembler enforces a finite length, CRC, framing and
assembly timeout. SMP supplies request/response matching fields.
The session token in RAM distinguishes the current logical host
session from stale requests after a reset or new establishment.
These checks are not authentication or anti-replay guarantees.

The framework does not track GPIO mode, output ownership, peripheral
state or resource safety; all of that belongs to the provider.
end(), startup and new sessions affect protocol state but do not
perform resource callbacks. An application must explicitly define
startup, release and disconnection behavior appropriate to its hardware.

## Portability and future work

The package declares avr and esp8266, targeting the classic ATmega328P
Nano and preliminary LoLin NodeMCU V3 USB-serial support. The ESP8266
default serial adapter disables core debug output on the protocol UART.
The example sketches own the board-dependent GPIO and LED polarity.
Other architectures listed in metadata or the historical
[platform design](../design/PLATFORMS.md) are not a support guarantee.
No numeric-pin board profile is required for named resources. The
application is responsible for platform-specific providers and
the transport implementation where the default Arduino Serial is
inappropriate.

Before claiming support for another board, validate its compiler,
core, transport, memory consumption, timing and TinyCBOR configuration,
and exercise the supported wire-profile boundaries and physical
application behavior. The protocol contracts should remain stable
across hardware implementations.

The [design documents](../design/) cover proposals and rationale;
do not interpret a future feature there as part of the current
public implementation.
