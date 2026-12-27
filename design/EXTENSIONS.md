# PinBridge — Application Service Extension Architecture

**Status:** Forward design, for review before implementation.

[REQUIREMENTS.md](REQUIREMENTS.md), [PROTOCOL.md](PROTOCOL.md) and [ARDUINO_API.md](ARDUINO_API.md) define the initial remote GPIO controller. This document establishes how it shall evolve into a controller for application-specific Arduino services without requiring the basic transport or GPIO implementation to be rewritten.

Version 1.0 shall be designed with this separation of responsibilities from the outset. The public service registration API and application service commands below are proposed for a subsequent protocol version; no application service implementation is required for the first prototype.

## 1. Architectural boundary

```text
Host application (e.g. Raspberry Pi Python application)
                          |
                       USB serial
                          |
                  PinBridge transport
                          |
                  PinBridge dispatcher
                     /           \
            Built-in GPIO    Application service
               operations      dispatch (future)
                     |           |
                Arduino GPIO   Surrounding sketch
                                 |
                         Sensor/radio/device library
                                 |
                              Hardware
```

The transport handles serial input, line framing, size limits, transaction identifiers, response generation and transmission. It shall not contain sensor-, radio- or device-specific logic.

The dispatcher accepts a validated request and directs it to the appropriate command handler.

The built-in GPIO handler implements the generic MODE, READ, WRITE, ANALOG, PWM, RELEASE and RESET operations. PING and VERSION are controller-level operations.

An application service handler implements a higher-level operation defined by the surrounding sketch. It may call existing Arduino libraries, use peripherals, or inspect values computed by the sketch. It shall not implement serial input or output.

For version 1.0, only the built-in handlers are needed. The dispatcher can be a simple function or a small fixed command table; a class hierarchy, dynamic loading, virtual dispatch and heap allocation are not required.

## 2. Application services

The intended abstraction is a named service with named operations.

Examples:

| Service | Operation | Possible result |
|---|---|---|
| THERMO55 | READ | Latest temperature in a documented unit |
| RF24 | AVAILABLE | Whether a packet is ready |
| RF24 | STATUS | Radio/application status |
| COUNTER | READ | A locally measured event count |

These names and operations are illustrative application contracts, not new built-in commands.

For instance, an Arduino sketch or device library can perform the complete timing-sensitive temperature measurement or RF24 transaction. The host sends one high-level request and receives the result. It need not drive individual bus transitions over USB.

Existing Arduino application code shall remain responsible for initializing and servicing its peripherals. PinBridge provides the communication interface; it does not replace device libraries or require the surrounding sketch to reorganize them around GPIO emulation.

## 3. Proposed wire extension

Application service requests shall use a separate command namespace:

```text
<id> CALL <service> <operation> [<argument> ...]
```

The CALL envelope makes the distinction between built-in commands and application-defined commands explicit. A service name or operation cannot collide with a built-in command.

Service and operation names use uppercase ASCII letters, digits and underscores; proposed maximum length is 12 characters each, beginning with a letter.

The existing response framing shall be retained:

```text
<id> OK [<result> ...]
<id> ERR <error_code>
```

Illustrative exchanges (H> and N> are not transmitted):

```text
H> 101 CALL THERMO55 READ
N> 101 OK 237
H> 102 CALL RF24 AVAILABLE
N> 102 OK 1
```

For this illustrative temperature service, 237 could mean 23.7 degrees Celsius if that is the service's documented convention. The units, scaling and representation are defined by the service, not PinBridge.

Every service should support a VERSION operation reporting its own application protocol version, independently of PinBridge's VERSION command:

```text
H> 103 CALL THERMO55 VERSION
N> 103 OK 1.0
```

This permits the host to check that a known service is available and compatible without adding a general device discovery mechanism.

An unmodified version 1.0 controller does not implement CALL and shall respond with UNKNOWN_COMMAND. A later protocol version shall explicitly define support for CALL and the applicable version compatibility rules. CALL is reserved as the proposed extension envelope; it is not a requirement to accept it in version 1.0.

### 3.1 Arguments, results and message size

The initial extension shall preserve the existing ASCII line framing and 63-byte payload limit. Request arguments shall use the existing valid token alphabet (uppercase letters, digits and underscores), unless a subsequent protocol revision explicitly relaxes it.

Application results may use bounded printable ASCII tokens containing letters, decimal digits, underscores, decimal points and minus signs. Tokens shall not contain whitespace or framing characters. For example, signed sensor readings can be returned as decimal counts rather than encoded binary structures.

A service shall document its argument grammar, return value representation, units, bounds and errors. Arbitrary strings, JSON and opaque binary data are not implicit features of the CALL envelope.

The length limit applies to the entire request or response, including the identifier and envelope. A full 32-byte RF24 payload encoded as hexadecimal would need 64 characters before any framing overhead; it cannot fit in a single version 1.0-sized line. Such a service will need a defined bounded chunking or compact encoding scheme. No truncation, larger unbounded buffer or implicit fragmentation is permitted.

## 4. Proposed Arduino extension API

The initial public API may remain as specified in ARDUINO_API.md. The following declarations illustrate an extension API to be designed and implemented later:

```cpp
using ServiceHandler = ServiceStatus (*)(
    const ServiceRequest& request,
    ServiceReply& reply,
    void* context);

// Proposed additional PinBridge method:
bool registerService(const char* name,
                     ServiceHandler handler,
                     void* context = nullptr);
```

These declarations are a design sketch, not a complete header. ServiceStatus, ServiceRequest and ServiceReply are proposed types whose details are specified conceptually below.

A function pointer and optional context pointer are sufficient. The sketch can register a plain function or a static adapter to an application object. There is no requirement for std::function, captured lambdas, dynamic allocation or an inheritance hierarchy.

### 4.1 Registration

- Register named services before begin().
- The registry shall use fixed-size storage with a documented compile-time capacity. The exact service count remains to be determined from the Nano's SRAM budget.
- A duplicate or invalid name, null handler, exhausted registry or registration while active shall return failure without changing existing registrations.
- Registration shall not allocate memory or configure pins. The name, handler and context shall remain valid for the lifetime of the registration; string literals and static application objects are the expected usage.
- Registrations persist across end() and begin() of the same controller instance.
- Dynamic registration, removal and discovery are not needed initially.

### 4.2 Request view

The dispatcher validates the request framing, transaction identifier, CALL envelope and service name before invoking a handler.

The handler receives a bounded, read-only view containing:

- The operation name.
- The number of argument tokens.
- Access to individual argument tokens.

The request view borrows the controller's command storage and is valid only during the handler call. The handler shall not retain pointers to it. The handler validates operation-specific argument counts, types, ranges and application state before producing side effects.

The handler does not require the transaction identifier or a reference to the serial port. Those remain the responsibility of the protocol layer.

### 4.3 Reply builder

The handler writes its result through a bounded reply builder, for example through append-token operations. The builder shall check token syntax and the remaining payload capacity, including the space needed for response framing.

The dispatcher, not the handler, adds the identifier, success or failure indication, error code and line terminator and schedules transmission.

There shall be exactly one response per completed application request. A handler shall not print to Serial, send partial replies, emit unsolicited messages or recursively call PinBridge update().

If the builder overflows or receives an invalid token, the dispatcher shall return an appropriate error instead of silently transmitting a truncated or malformed reply. An error detected after a peripheral side effect cannot in general undo that side effect; service code should check response capacity and validate arguments before acting when feasible.

### 4.4 Service errors

The initial extension can reuse the relevant built-in errors, such as BAD_ARG_COUNT, BAD_VALUE and UNSUPPORTED, plus a small proposed service-specific vocabulary:

| Code | Meaning |
|---|---|
| UNKNOWN_SERVICE | No service with the requested name is registered. |
| UNKNOWN_OPERATION | The service does not implement the requested operation. |
| SERVICE_BUSY | The operation cannot currently proceed without waiting. |
| SERVICE_ERROR | A device or application operation failed. |
| REPLY_TOO_LONG | The generated reply exceeds the permitted line size. |
| BAD_REPLY | A handler produced an invalid reply token or structure. |

The handler returns a status, not preformatted protocol text. The dispatcher translates the status into a protocol reply.

Application-level device failures do not necessarily imply that an operation had no side effects. Each service must document its failure semantics. A transaction identifier is not a guarantee of exactly-once execution, and the host must not automatically replay a timed-out application mutation.

## 5. Cooperative execution

Service handlers execute synchronously in the ordinary PinBridge update() context, not in an interrupt handler or worker thread. Simple peripheral transactions may be completed immediately if they have bounded execution time compatible with regular serial servicing.

Long-running work shall be driven by the surrounding sketch's cooperative application logic. A service can return a cached measurement, initiate an operation, or report its status without blocking until completion.

A future service may define START, STATUS and RESULT operations, where appropriate, for a host to initiate and poll a longer operation. Version 1.0 does not need an event system, and the proposed first CALL extension does not require unsolicited messages.

The application loop remains conceptually simple:

```cpp
void loop() {
  bridge.update();
  // Service local application state and peripherals.
}
```

A future RF24 service can use the existing RF24 library and keep radio timing and state on the microcontroller. A temperature service can maintain readings locally and respond quickly with the most recent result. The serial protocol does not prescribe either service's internal scheduling.

## 6. Pin reservations and application ownership

An application service shall operate only on pins and peripherals owned by the surrounding sketch. The sketch reserves the relevant pins using the Arduino public API before enabling remote GPIO operation.

For example, an integrated Nano/nRF24L01 board with CE on D10, CSN on D9 and SPI on D11–D13 must reserve the radio-related pins if its RF24 service uses them. A standard GPIO command directed at any of those pins is rejected rather than allowed to disrupt the radio transaction.

Reservation is independent of service registration. PinBridge does not infer a service's electrical wiring or automatically reserve its pins.

A built-in RESET releases only GPIO pins claimed by PinBridge. It shall not reset a service, unregister it or change the service's application reservations. If a service needs a reset operation of its own, it must define and document one explicitly.

## 7. Host-side design implications

A host such as PyPinBridge should eventually expose two distinct interfaces over a shared transport:

- The Raspberry Pi GPIO compatibility API, which translates BCM/BOARD pin numbers and invokes built-in GPIO commands.
- An application service client, which invokes named services and their operations without involving the GPIO pin map.

A possible future Python call is:

```python
result = bridge.call("THERMO55", "READ")
```

Higher-level Python adapters can convert raw service results into meaningful values or device-specific objects. PinBridge itself does not need a Python library for each service.

Both interfaces must share the same serial connection, request identifiers, timeout handling and serialization of outstanding requests. They shall not open competing independent serial connections to the same Nano.

Protocol-version checking, resynchronization and no-blind-replay behaviour remain applicable to both interfaces.

## 8. Requirements for the initial implementation

Even without public service registration or CALL support, the first PinBridge implementation shall preserve the following architectural boundaries:

1. The line receiver and response transmitter are independent of individual command semantics.
2. The dispatcher receives validated request tokens and routes them to built-in handlers.
3. GPIO ownership, mode and hardware operations are independent of serial line formatting.
4. Built-in handlers return structured success, result or error information to a common response path.
5. The implementation avoids assumptions that all future commands contain a GPIO pin argument or that all responses represent a GPIO value.
6. The Arduino sketch retains ownership of its main loop and any reserved peripherals.
7. The Python companion's serial transport is separate from its GPIO numbering and compatibility layer.

These constraints permit straightforward extension later without requiring an unused callback registry, service types or device drivers in the version 1.0 implementation.

## 9. Decisions remaining for the extension release

- Exact request-view, reply-builder and status API signatures.
- Maximum registry size and measured SRAM usage on the classic Nano.
- The protocol version and compatibility scheme introducing CALL.
- Detailed RF24 payload transport and any application-specific sensor contracts.
- Whether unsolicited service events or additional transports are useful after the initial polling model is proven.

The architecture is defined now; the version 1.0 deliverable remains the small, general-purpose remote GPIO controller.
