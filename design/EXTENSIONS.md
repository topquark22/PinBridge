# PinBridge — Application Service Architecture

**Status:** Resource, named method and custom service registration implemented; native and physical acceptance results are recorded by release in [Validation](../docs/VALIDATION.md).

**Resource architecture revision:** The v2.0 contract in [PROTOCOL.md](PROTOCOL.md) and [ARDUINO_API.md](ARDUINO_API.md) replaces the physical-pin GPIO service with explicitly registered named resources (group 64) and adds individual named application methods (group 66). Custom application service registration and dispatch remain available. All hardware ownership and cleanup belong to the sketch.

[REQUIREMENTS.md](REQUIREMENTS.md), [PROTOCOL.md](PROTOCOL.md) and [ARDUINO_API.md](ARDUINO_API.md) define PinBridge as a lightweight SMP-compatible server for discoverable embedded-controller services. [PLATFORMS.md](PLATFORMS.md) describes platform and transport portability; its former GPIO profile and backend provisions are superseded.

Version 2.0 shall retain this separation of responsibilities. Minimal named method and custom service registration and dispatch mechanisms are part of the design, but no specific sensor or radio service implementation is required for the first prototype.

## 1. Architectural boundary

```text
Host application (e.g. Raspberry Pi Python application)
                          |
                      SMP client
                          |
             USB serial (initial transport)
                          |
                SMP transport/framing
                          |
                  SMP/CBOR dispatcher
               /        |        |        \
      Discovery      Named     Named     Registered
      and metadata   resources methods   service groups
                        |        |        |
                       Registered sketch callbacks
                                 |
                       Application objects/libraries
                                 |
                      Hardware or software state
```

The transport adapter handles connection-specific input and output. The SMP framing layer handles serial encoding, fragment reassembly, size limits, CRC and transmission. The common SMP dispatcher validates the envelope, correlates requests and responses and checks the session, then routes each validated request to the registered group and command handler. The CBOR layer provides bounded payload processing. These layers shall not contain sensor-, radio-, device- or board-specific application logic.

Standard SMP management and enumeration groups provide basic connection and discovery operations. The PinBridge metadata group reports device information, application identity and service interface versions, and establishes the logical application session. The GPIO group discovers named logical resources and invokes their expressly registered operation callbacks. The named method group discovers and invokes individual registered application methods with arbitrary application-defined semantics. Neither group accesses GPIO or other peripherals directly.

An application service handler implements a higher-level operation defined by the surrounding sketch or a library. It may call existing Arduino libraries, use peripherals, or inspect values computed by the sketch. It shall not implement serial input or output.

A minimal fixed registry and bounded dispatcher suffice. A class hierarchy, dynamic loading, virtual dispatch and heap allocation are not required. GPIO and named methods are exposed only when the respective registry is nonempty; a controller can expose either, both or neither, independently of custom groups.

## 2. Application services

An application can expose individual named methods without managing SMP group or command IDs (Section 4.5). For a reusable interface with multiple independently versioned commands, it may instead register a custom service. A custom service is a discoverable SMP management group with an independent, versioned interface contract and explicitly defined command IDs. The numeric group ID is scoped to the controller's registered groups; the stable service identity is independent of that numeric assignment.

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

### 2.1 Service identity and versions

A service descriptor declares:

- A numeric SMP group ID assigned by the sketch or library integration.
- A stable ASCII contract name from a project-controlled namespace, such as `org.example.thermo55`.
- A major/minor interface version independent of the PinBridge library, application, SMP envelope and named method contract versions.
- The supported command IDs and whether each supports SMP read, write, or both.
- A handler and optional context for the surrounding sketch.

Group 64 is the PinBridge GPIO service, 65 is PinBridge metadata/session, 66 is the named method service, and 67–255 are reserved for future PinBridge service definitions. Application/library groups use 256–65535 under the initial allocation convention. These are not globally assigned SMP group numbers. Duplicate or otherwise conflicting group assignments are rejected at registration time; independent libraries may choose different numeric groups when combined on a device. If multiple instances of the same contract are needed, give each a distinct group ID and an application-defined instance association; do not guess an instance on the host.

Use standard SMP group 10 enumeration to discover group IDs and PinBridge metadata group 65 command 2 to retrieve each private group's contract name and version. This permits a host adapter that knows a contract to locate it despite a locally assigned group number. It does not automatically teach arbitrary command semantics to an unknown host.

A major revision denotes an incompatible contract change; a minor revision may add backwards-compatible commands or response fields. A host shall verify that it supports the discovered contract and version, and shall not invoke undocumented commands. The application/sketch version describes what has been deployed and does not substitute for an individual service interface version.

### 2.2 Schemas

Each private service defines its CBOR requests, responses and errors in a documented contract using [CDDL (RFC 8610)](https://www.rfc-editor.org/rfc/rfc8610.html). Host-side adapters may ship schemas with their source or packages. The microcontroller need not store schema files or parse CDDL at runtime. Runtime group discovery identifies the interface; full schema discovery or transfer is a future extension.

Contracts must specify supported read/write operations, argument types and bounds, units, result types, error handling and side effects. Binary payloads use CBOR byte strings rather than text encodings. The implementation shall use TinyCBOR-Embedded as its internal bounded CBOR backend, subject to AVR qualification as described in [PLATFORMS.md](PLATFORMS.md). Service contracts and handlers shall remain independent of the particular CBOR library.

## 3. Wire interface

Application calls use the existing SMP group/command IDs, read/write operation, sequence number and CBOR payload; there is no separate ASCII CALL envelope. Every private application request carries the eight-byte session token defined in PROTOCOL.md in the top-level CBOR map under the reserved `sid` key. Only a current session may access private application operations. Successful responses echo the token as specified by the common dispatcher.

Illustrative application contracts (IDs are examples, not allocated protocol assignments):

| Group ID | Contract | Command ID | SMP operation | Service-specific result |
|---:|---|---:|---|---|
| 256 | org.example.thermo55 | 0 | read | `{"temp":237}` |
| 257 | org.example.rf24 | 0 | read | `{"available":true}` |

The full first request (excluding its SMP header) might use the CBOR map `{"sid":h'0123456789ABCDEF'}`; its response maps the same token and the temperature result. For this illustrative temperature service, 237 could mean 23.7 degrees Celsius if that is the service's documented convention. The units, scaling and representation are defined by the service, not PinBridge.

The existing SMP v2 success/error conventions remain authoritative. Group-specific errors are returned in the standard `err` map with the service group and its documented nonzero code. Standard management errors use `rc`. An unknown group or command is an explicit standard error. A session failure returns the common group 65 NO_SESSION error without invoking the service.

### 3.1 Arguments, results and message size

All initial private service requests and successful responses are single bounded CBOR maps. All data including the eight-byte SMP header and common session field must fit within the advertised message capacity. The provisional Nano limit is 128 bytes for the decoded SMP message, including its header; framing length and CRC overhead are handled separately. Larger boards may advertise larger bounded capacities.

The codec validates map structure, known keys, lengths, types, integer ranges and nesting before service side effects. A service shall validate the meaning of its arguments and current application state; it shall not silently accept a malformed value. Request maps may reject unrecognized or duplicate keys, as defined in PROTOCOL.md. A successful service result must not introduce reserved protocol keys (`sid`, `rc`, `err`); they are managed by the dispatcher.

An RF24 payload of up to 32 bytes fits in a bounded CBOR byte string without the 64-character hexadecimal encoding required by the obsolete ASCII draft, provided the full response and its other metadata fit the configured packet budget. Larger data needs an explicit bounded chunking or polling service contract. No truncation, unbounded allocation or implicit application-level fragmentation is permitted. SMP serial fragmentation divides a transport message into fragments but does not increase the receiver's total message capacity.

## 4. Proposed Arduino service API

The public API is specified in ARDUINO_API.md. The following declarations illustrate the extension boundary; they are declarations only, not implementation code.

```cpp
using ServiceHandler = ServiceStatus (*)(
    const ServiceRequest& request,
    ServiceReply& reply,
    void* context);

// Proposed PinBridge method:
bool registerService(const ServiceDescriptor& descriptor,
                     ServiceHandler handler,
                     void* context = nullptr);
```

ServiceDescriptor, ServiceStatus, ServiceRequest and ServiceReply are proposed types whose exact representation and method signatures remain implementation-design decisions. The descriptor must carry the group ID, contract identity, version and command/operation information from Section 2.1.

A function pointer and optional context pointer are sufficient. The sketch can register a plain function or a static adapter to an application object. There is no requirement for std::function, captured lambdas, dynamic allocation or an inheritance hierarchy.

### 4.1 Registration

- Register services before begin().
- The registry uses fixed-size storage with a capacity of four custom services, subject to confirmation from the Nano's SRAM budget. Store immutable descriptors and names in flash where practical, including AVR-aware flash access.
- A duplicate or reserved group ID, invalid name or command descriptor, null handler, exhausted registry or registration while active shall return failure without changing existing registrations.
- The declared group ID shall be unique on the device. Distinct instances of the same contract can register distinct group IDs; dispatch and host selection must remain unambiguous.
- Registration shall not allocate memory or configure pins. The descriptor, name, handler and context shall remain valid for the lifetime of the registration; string literals and static application objects are the expected usage.
- Registrations persist across end() and begin() of the same controller instance.
- Dynamic registration, removal and downloadable code or schemas are not needed initially. Bounded runtime group discovery is required.
- The GPIO and named method groups are absent if their respective registries are empty. Standard SMP echo, parameters, enumeration and PinBridge metadata/session handlers remain available.

### 4.2 Request view

The dispatcher validates the SMP envelope, supported group/command/operation, complete bounded CBOR map and required session before invoking a handler.

The handler receives a bounded, read-only view containing:

- The read/write operation and command ID.
- Access to the service-specific CBOR fields using bounded typed reads.

The request view borrows the controller's command storage and is valid only during the handler call. The handler shall not retain pointers to it. The handler validates operation-specific fields, types, ranges and application state before producing side effects.

The handler does not require the SMP sequence number, session token or a reference to the serial port. Those remain the responsibility of the protocol layer. The token is not an authentication credential.

### 4.3 Reply builder

The handler writes its result through a bounded CBOR reply builder, for example through typed map-entry operations. The builder shall check field types, reserved keys and remaining capacity, including space needed for the SMP envelope and session field.

The dispatcher, not the handler, adds the matching SMP response header, session field on successful private calls, or the appropriate standard or group-specific error payload. It schedules transmission through the common bounded output path.

There shall be exactly one response per completed application request when communication is possible. A handler shall not print to Serial, send partial replies, emit unsolicited messages or recursively call PinBridge update().

If the builder overflows or receives an invalid field, the dispatcher shall return an appropriate SMP error instead of silently transmitting a truncated or malformed reply. An error detected after a peripheral side effect cannot in general undo that side effect; service code should check response capacity and validate arguments before acting when feasible.

### 4.4 Service errors

The initial extension reuses standard SMP management errors for malformed requests, unsupported commands, resource exhaustion, busy state and message-size failures. An application-specific error uses the service's group ID and a documented nonzero group error code. The service descriptor or schema contract specifies the meaning; application code does not allocate numeric codes in a global error namespace.

The handler returns a status, not preformatted protocol data. The dispatcher translates the status into an SMP v2 response.

Application-level device failures do not necessarily imply that an operation had no side effects. Each service must document its failure semantics. A transaction sequence number is not a guarantee of exactly-once execution, and the host must not automatically replay a timed-out application mutation.

### 4.5 Registering individual named methods

For an application that simply needs to invoke one or more arbitrary sketch-defined operations, requiring the sketch to allocate and dispatch custom SMP groups is unnecessary. The named method service in [PROTOCOL.md](PROTOCOL.md) Section 4.4 provides a lightweight alternative, independent of GPIO resources and of custom groups.

```cpp
struct MethodDescriptor {
  const char* name;
  uint8_t operations;
};

// Proposed PinBridge method:
bool registerMethod(const MethodDescriptor& descriptor,
                    ServiceHandler handler,
                    void* context = nullptr);
```

The descriptor declares one stable name and either `ServiceRead` (1) for a read-only operation or `ServiceWrite` (2) for an operation that may mutate application state. Names are unique within the method registry; no resource, group or command ID is required. The handler is the same callback type used by `registerService()`, with the same fixed-memory, pre-start registration, descriptor/context lifetime and cooperative execution rules. The registry has a bounded build-time capacity (default ten methods) and a method can be discovered by name and declared operation. It is not an automatic catalogue of every function in the sketch.

The dispatcher handles session and method selection, validates the bounded CBOR map, and supplies a read-only view of only the method arguments (not the reserved `sid` or `method` fields). A method handler validates its complete argument contract, including field count, expected names, types and ranges, before calling its application function. A handler may call a free function, a static method or an instance method through an optional object context pointer; it may ignore the request for a zero-argument method after validating it. The reply builder writes typed result fields, or none for a void operation. It is not necessary to generate a custom service dispatcher or use an inheritance hierarchy.

The initial argument and result types are the same bounded integer, Boolean, text and byte-string types available through `ServiceRequest` and `ServiceReply`. Arbitrary C++ signatures may be adapted explicitly; the server does not dynamically invoke C++ function addresses, inspect native argument layouts, derive schemas from signatures or marshal arbitrary objects. Additional typed convenience wrappers may be considered separately without changing the wire interface.

Method-specific schemas and application error codes (256–65535) are part of the sketch's documented application contract identified by its name/version. The host discovers the method names and read/write classification but must know the argument and result semantics before invoking a method. The group 66 interface version identifies the generic discovery and CALL protocol, not the application-specific signatures. A method schema can evolve with the application version; incompatible changes must be identified as such. Packet bounds, prior validation, response-builder error behavior and side-effect uncertainty apply as for custom services.

## 5. Cooperative execution

Named method and custom service handlers execute synchronously in the ordinary PinBridge update() context, not in an interrupt handler or worker thread. Simple peripheral transactions may be completed immediately if they have bounded execution time compatible with regular serial servicing.

Long-running work shall be driven by the surrounding sketch's cooperative application logic. A service can return a cached measurement, initiate an operation, or report its status without blocking until completion.

A future service may define START, STATUS and RESULT operations, where appropriate, for a host to initiate and poll a longer operation. Version 2.0 does not need an event system and does not require unsolicited messages.

The application loop remains conceptually simple:

```cpp
void loop() {
  bridge.update();
  // Service local application state and peripherals.
}
```

A future RF24 service can use the existing RF24 library and keep radio timing and state on the microcontroller. A temperature service can maintain readings locally and respond quickly with the most recent result. The SMP protocol does not prescribe either service's internal scheduling.

## 6. Application ownership

The sketch owns all pins, peripherals and application state used by resource, method or service callbacks. For example, an integrated Nano/nRF24L01 board with CE on D10, CSN on D9 and SPI on D11–D13 need not reserve these pins with PinBridge: no GPIO resource is exposed unless expressly registered by the sketch. Any shared hardware access among its own callbacks must be coordinated by the application.

There is no implicit GPIO RESET, release, resource callback or application method execution during startup, shutdown, discovery, session establishment or reconnect. If an application requires a reset or coordinated cleanup, it can register a named method or a custom service command with an explicit contract.

## 7. Host-side design implications

A host such as PyPinBridge should expose complementary interfaces over a shared SMP client:

- The native resource API, which accesses registered GPIO resources by name.
- The Raspberry Pi GPIO compatibility API, which translates BCM/BOARD pin numbers into explicitly mapped resource names and invokes the GPIO service.
- A named method client, which discovers the application's named methods and invokes them with documented named arguments, independently of GPIO or custom group IDs.
- An application service client, which locates a registered service by known contract identity/version and invokes its documented commands without involving the GPIO pin map.

Possible future Python convenience calls are:

```python
bridge.call("setThreshold", {"value": 42})
result = bridge.call("getThreshold")
result = bridge.service("org.example.thermo55").read(0)
```

This is an illustrative host API, not a new protocol command. Higher-level Python adapters can convert raw service results into meaningful values or device-specific objects. PinBridge itself does not need a Python library for each service. The host must use an explicit selection if more than one matching service instance exists.

All interfaces must share the same transport, session, SMP sequence identifiers, timeout handling and serialization of outstanding requests. They shall not open competing independent serial connections to the same controller.

Protocol-version checking, service contract compatibility, resynchronization and no-blind-replay behaviour remain applicable to all interfaces. The named method client checks the method service contract, application contract and discovered operation before selecting SMP read or write for CALL.

## 8. Requirements for the initial implementation

The first implementation shall preserve the following architectural boundaries:

1. Transport adapter and SMP serial framing are independent of individual command semantics.
2. The dispatcher validates the envelope and routes requests to registered group/command handlers.
3. All hardware operations, resource state and application method bodies belong to the sketch and are independent of SMP and CBOR data representation.
4. Built-in and application handlers return structured success, result or error information to a common response path.
5. The implementation avoids assumptions that all commands contain a GPIO pin argument or that all responses represent a GPIO value.
6. The Arduino sketch retains ownership of its main loop and all peripherals.
7. The Python companion's SMP transport/client is separate from its GPIO numbering and compatibility layer.
8. Transport portability is independent of the dispatcher and the resource, method and application service model.
9. A minimal registered application service and an individual named application method can each be discovered and invoked using an independent SMP client without adding a peripheral driver or altering the engine.
10. Additional static SRAM, flash and worst-case stack use shall be measured on Nano; fixed registry/buffer limits shall be adjusted if required.

### 8.1 Additional transports (future)

USB serial remains the initial transport for every supported board. Future adapters should use the published SMP BLE or UDP transport where appropriate (for example BLE on XIAO MG24 or UDP over Wi-Fi on ESP8266). Other transports, including an appropriate IP-based link over Thread, can be considered without changing application service contracts. The underlying transport's packetization, bounded reassembly, backpressure and connection lifecycle remain separate from the dispatcher.

SMP framing, CRC and a logical session token do not authenticate a peer or authorize a GPIO or application operation. Before exposing any remote transport, specify authenticated pairing or sessions, authorization for each enabled group, integrity/confidentiality and replay protection as appropriate, and exclusive session/recovery policies. No unauthenticated GPIO, shell or other application control interface shall be exposed on an untrusted network. No wireless stack or remote-access implementation is required for version 1.0.

## 9. Decisions remaining

- Exact descriptor, request-view, reply-builder and status API signatures.
- Qualify the selected TinyCBOR-Embedded backend, including the Arduino port's upstream security fixes, bounded memory, flash footprint and AVR compatibility; the minimum Arduino package version is declared in `library.properties`.
- Maximum registry size and measured SRAM/stack use on the classic Nano; use incremental discovery and fixed buffer limits.
- Detailed RF24 and other application service contracts and CDDL schemas.
- Service group allocation guidance for additional libraries and multiple instances.
- Whether unsolicited service events or additional transports are useful after the initial polling model is proven.

The architecture remains a small SMP-compatible server with explicitly registered resources, named application methods and custom services, not a collection of application peripheral drivers.
