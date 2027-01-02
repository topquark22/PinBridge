# PinBridge — Arduino Public API

**Status:** Resource-based interface v2.0 implemented; native regression, classic Nano compilation and physical acceptance results are recorded by release in [Validation](../docs/VALIDATION.md). This API supersedes the former physical-pin API.

This document specifies the proposed Arduino-facing C++ interface for the PinBridge library, a small SMP-compatible server with discoverable services. It complements [REQUIREMENTS.md](REQUIREMENTS.md) and [PROTOCOL.md](PROTOCOL.md). The declarations and sketches below illustrate the proposed API; they are not implementation code.

## 1. Design objectives

- Keep the Arduino API small while requiring the sketch to explicitly register every logical GPIO resource, named application method and custom service it exposes.
- Bring up the classic ATmega328P Nano first, and design for the Nano/Uno, XIAO SAMD21, XIAO MG24 and NodeMCU V3 portability targets described in [PLATFORMS.md](PLATFORMS.md).
- Keep the shared controller independent of CPU architecture, the selected Arduino serial class, board pin layouts and GPIO implementation.
- Allow PinBridge to coexist with an ordinary Arduino application without taking ownership of any pins or other hardware resources.
- Identify resources by application-defined names in the Arduino API and wire contract. Raspberry Pi numbering and mapping belong exclusively to PyPinBridge; native Arduino pin numbers belong exclusively to the sketch and its hardware providers.
- Delegate all GPIO operations to explicitly registered callbacks. PinBridge itself shall not call `pinMode()`, `digitalRead()`, `digitalWrite()`, `analogRead()`, `analogWrite()` or equivalent hardware-access routines, directly or through an internal default adapter.
- Avoid dynamic allocation in the controller, SMP framing, CBOR decoding/encoding, resource and service registries and reply buffering.
- Do not require GPIOUtils or any other additional Arduino library for the initial release. A sketch can use GPIOUtils as-is and expose its processed values through callbacks.

## 2. Header and class

The proposed public header and class are named `PinBridge.h` and `PinBridge`, respectively.

The following is a declaration-only synopsis. Private members, implementation details and packaging are intentionally omitted.

```cpp
#include <Arduino.h>

class PinBridgeTransport;
struct ServiceDescriptor;
class ServiceRequest;
class ServiceReply;
struct ServiceStatus;

enum : uint8_t {
  ServiceRead = 1,
  ServiceWrite = 2
};

struct MethodDescriptor {
  const char* name;
  uint8_t operations;
};

using ServiceHandler = ServiceStatus (*)(const ServiceRequest& request,
                                        ServiceReply& reply,
                                        void* context);

enum class ResourceMode : uint8_t {
  Input = 0,
  InputPullUp = 1,
  Output = 2
};

enum ResourceModeMask : uint8_t {
  ResourceModeInput = 1 << 0,
  ResourceModeInputPullUp = 1 << 1,
  ResourceModeOutput = 1 << 2
};

enum class ResourceStatus : uint8_t {
  Ok = 0,
  Unsupported = 3,
  BadMode = 4,
  BadValue = 5,
  NotConfigured = 6,
  WrongMode = 7,
  Failed = 8,
  Busy = 9
};

struct ResourceDescriptor {
  const char* name;
  uint8_t modes;
  ResourceStatus (*configure)(void* context, ResourceMode mode, bool initial);
  ResourceStatus (*read)(void* context, bool& value);
  ResourceStatus (*write)(void* context, bool value);
  ResourceStatus (*analog)(void* context, uint16_t& value);
  ResourceStatus (*pwm)(void* context, uint8_t duty);
  ResourceStatus (*release)(void* context);
};

class PinBridge {
public:
  PinBridge();
  explicit PinBridge(PinBridgeTransport& transport);

  bool begin(unsigned long baud = 115200);
  void update();
  void end();

  bool setApplicationInfo(const char* name, const char* version);
  bool registerResource(const ResourceDescriptor& descriptor,
                        void* context = nullptr);
  bool registerMethod(const MethodDescriptor& descriptor,
                      ServiceHandler handler,
                      void* context = nullptr);
  bool registerService(const ServiceDescriptor& descriptor,
                       ServiceHandler handler,
                       void* context = nullptr);

  PinBridge(const PinBridge&) = delete;
  PinBridge& operator=(const PinBridge&) = delete;
};
```

There are four groups of public functionality:

- **Lifecycle:** initialize the SMP server, service incoming requests, and stop it.
- **Service configuration:** declare application identity and explicitly register additional SMP command groups before initialization.
- **Method registration:** expose individual sketch-defined operations by name, using the bounded service handler interface rather than allocating a custom SMP group or command ID. Group 66 is enabled only when a method is registered.
- **Resource registration:** declare named GPIO resources and their callbacks before initialization. Group 64 is enabled only when at least one resource is registered.

Even a dedicated bridge must register its resources explicitly. The old `enableGPIO()`, `reservePin()`, `unreservePin()`, `isReserved()`, `isClaimed()`, `releasePin()` and `releaseAll()` methods are removed from the proposed v2 API. There is no automatic board GPIO exposure or compatibility adapter inside PinBridge.

## 3. Lifecycle API

### 3.1 Constructors

```cpp
PinBridge();
explicit PinBridge(PinBridgeTransport& transport);
```

Bind the controller to the selected board's default USB-connected serial adapter, or to an explicitly supplied compatible transport adapter. The default resolves to the board's supported `Serial` interface, whether UART-backed or native USB CDC. Transport availability is selected at build time using the Arduino board configuration; no board-specific GPIO profile is selected or required. If the core does not provide a compatible default `Serial`, define `PINBRIDGE_NO_DEFAULT_TRANSPORT` consistently for all library and sketch translation units and construct PinBridge with an explicit compatible adapter. This omits the default constructor and driver.

The constructor shall:

- Bind the selected byte transport.
- Initialize the controller's internal configuration and inactive state.
- Not start serial communication, configure application GPIO, or send a protocol message.

PinBridge does not own the lifetime of an explicitly supplied transport object. The referenced object must outlive the controller.

The initial byte transport adapter contract shall include initialization and shutdown, bounded nonblocking reads and writes (including partial writes and transmit backpressure), without a GPIO reservation or ownership interface. The adapter shall preserve the ordered byte stream and report initialization failure. SMP serial framing, Base64, CRC and bounded fragment reassembly belong to a separate transport/framing layer, not the GPIO handler; future packet-oriented SMP adapters may use the appropriate published transport specification. Native USB CDC and UART-backed `Serial` need not derive from the same concrete class; Arduino `Stream&` alone does not guarantee initialization or nonblocking writes. The final adapter type and method signatures remain implementation-design decisions; the declaration above is a proposed extension seam, not an implemented interface. A default statically allocated adapter shall suffice for a dedicated bridge on each supported board.

Multiple PinBridge instances competing for the same serial port are not supported. The sketch must coordinate any shared hardware accessed by its callbacks. The object is non-copyable.

### 3.2 begin()

```cpp
bool begin(unsigned long baud = 115200);
```

Initialize PinBridge and start its SMP server.

- The version 2.0 supported baud rate is 115200. Both `begin()` and `begin(115200)` select it. Other baud rates are outside the initial API contract and shall be rejected.
- Return `true` if the controller was successfully initialized locally.
- Return `false` if the controller is already active, the requested baud rate is unsupported or the selected adapter cannot initialize safely. A failed call shall not disturb an existing active controller.
- Start the selected transport adapter; use the protocol's 8N1 serial configuration for UART-backed transports. Native USB CDC must not wait indefinitely for the host to open the port.
- Clear framing, CBOR, transaction, session and reply state.
- Validate registered group IDs, resource, method and service descriptors and bounded registry capacities before activating the server.
- Activate the standard SMP echo, parameter and enumeration handlers, the PinBridge metadata/session group and registered services (including group 64 only if the resource registry is nonempty and group 66 only if the method registry is nonempty). Do not send unsolicited startup text or a READY notification.
- Do not execute any resource or method callback, initialize application hardware or modify resource state. Hardware initialization belongs to the sketch, before exposing the corresponding resource to the host.

A successful result means the Arduino controller is initialized. It does not mean that a host has connected, synchronized, discovered services, accepted their interface versions or established a logical session.

The sketch shall call `begin()` before servicing the protocol; initialization does not wait for a host.

### 3.3 update()

```cpp
void update();
```

Service the serial protocol cooperatively. The sketch should call this method frequently from `loop()`.

An update call shall:

- Service pending transport output without waiting for its transmit buffer to drain.
- Read available serial input into bounded SMP framing and fragment state.
- Retain incomplete frames between calls without executing them; enforce lengths, CRC and recovery policy.
- Decode and validate a complete SMP request, verify the session where required, and dispatch to the selected registered service as specified in PROTOCOL.md.
- Generate the appropriate response and preserve the ordering of protocol messages.
- Return control to the sketch after a bounded amount of work.

It shall not wait for a complete command, wait for the host to acknowledge a reply, introduce a deliberate delay, or block waiting for free transmit-buffer space.

The internal receive budget shall be finite per update. A proposed initial budget is at most 64 received wire bytes and at most one completed SMP request per call. Decoding or discarding an incomplete, oversized or malformed fragment may span multiple calls. Replies shall use bounded storage, and the controller may defer reading or processing more requests while a previous reply is pending transmission. These are implementation constraints, not new wire-level message types.

A registered callback may execute synchronously for its own bounded execution time. PinBridge cannot bound the execution time of arbitrary application code; the sketch must supply short, cooperative callbacks. The method is cooperative, not a hard real-time scheduler.

If called before a successful `begin()` or after `end()`, `update()` shall have no effect.

The application shall not call this method from an interrupt service routine, recursively, or concurrently with another operation on the same instance. The surrounding sketch must service it frequently enough to avoid exhausting the transport receive buffer. PinBridge cannot guarantee against incoming data loss if the application spends an excessive period away from `update()`.

### 3.4 end()

```cpp
void end();
```

Stop the controller and shut down its selected transport adapter.

- Do not invoke any resource or method callback or change resource state; the sketch is responsible for any hardware cleanup.
- Discard incomplete frames, pending replies and the active session token.
- Stop the serial interface and mark the controller inactive.
- Preserve the configured application identity and registered resources, methods and services, allowing the same instance to be initialized again.

Calling `end()` on an inactive controller has no effect.

This is a local lifecycle operation, not a serial protocol command. It does not promise delivery of a final reply to the host; the surrounding sketch should coordinate shutdown with the host first. The nonblocking servicing guarantee applies to `update()`, not to the underlying transport shutdown operation.

The application must call `end()` before destroying or reusing an active controller. The expected Arduino usage is a statically allocated instance with sketch lifetime.

### 3.5 Service configuration

The controller advertises a default application identity and no GPIO resources or named methods. Before `begin()`, the sketch may set its own application name/version, register resource descriptors, named methods and custom service groups. These operations return false on invalid data, identifier collision, exhausted capacity or an active controller; a failed operation leaves existing configuration unchanged. A successful call does not configure hardware. The registered descriptors, name strings, callbacks and optional context shall remain valid until the controller is destroyed. No dynamic registration while active or invocation of unregistered Arduino functions is permitted. See [EXTENSIONS.md](EXTENSIONS.md) for the custom service descriptor, callback and payload contracts. Named method and custom service registrations are independent of the GPIO resource registry.

### 3.6 registerMethod()

```cpp
bool registerMethod(const MethodDescriptor& descriptor,
                    ServiceHandler handler,
                    void* context = nullptr);
```

Register an individual application operation with a name and a callback before `begin()`. The descriptor's `operations` field must be either `ServiceRead` or `ServiceWrite`, according to whether the operation can have application-observable side effects. The name has the same syntax and length limits as a resource name, but method names are unique within their own registry. No custom numeric group or command ID is necessary. The optional context allows a static adapter to invoke a member function of an existing application object. A plain function can be registered using the same callback interface.

Registration returns false without modifying existing registrations on an invalid descriptor, duplicate name, null handler, exhausted method capacity or active controller. Descriptors, names and contexts follow the same lifetime rules as resource registrations. The bounded method registry persists across `end()` and `begin()`. Its default capacity is ten methods; override `PINBRIDGE_METHOD_CAPACITY` (1–255) with a compiler definition consistently for the library and sketch. Measure the resulting memory budget on the target. Registration and discovery shall never invoke a method.

The handler uses the existing `ServiceRequest`, `ServiceReply` and `ServiceStatus` types. It receives only method-specific argument fields, validates them, invokes its application operation, and writes any result fields. The handler may invoke any appropriate existing code, including methods of application objects, without PinBridge knowing its native function signature. C++ functions with arbitrary signatures need a callback adapter to translate the bounded CBOR fields into typed parameters and results. No C++ reflection, automatic native argument marshalling, or invocation by function address is required.

See [PROTOCOL.md](PROTOCOL.md) Section 4.4 and [EXTENSIONS.md](EXTENSIONS.md) for the wire, method handler and error contracts.

## 4. Resource registration

### 4.1 Resource identity

A resource is a named, application-defined signal or control with one or more supported operations. It need not correspond one-to-one with a hardware pin. A resource may expose an application variable, a GPIOUtils object's processed signal, or another hardware abstraction.

Names are case-sensitive, 1–24 ASCII bytes, matching `[A-Za-z0-9][A-Za-z0-9_.-]{0,23}`, and are unique in the GPIO resource registry. Names are independent of native Arduino constants and Raspberry Pi numbering. A numeric enumeration index is used only for discovery, never for accessing a resource.

The application defines the names and their meaning. Two sketches on different boards can offer the same application contract, names and callbacks while using completely different underlying hardware. Host applications should use names directly. An RPi.GPIO emulation layer may supply an explicit application-specific BCM/BOARD-to-resource mapping.

### 4.2 registerResource()

```cpp
bool registerResource(const ResourceDescriptor& descriptor,
                      void* context = nullptr);
```

Register a resource before starting the controller. The descriptor supplies the name, an optional supported-mode bitmask, and a callback pointer for each supported operation; use `nullptr` for absent operations. At least one callback is required. If `configure` is non-null, the mask must contain at least one supported mode and no unknown bits; if null, the mask must be zero. The descriptor need not expose every GPIO operation. The optional C++11 `ResourceBuilder` constructs the same aggregate using named chainable callback setters (see [ResourceBuilder](../docs/GPIO.md#resourcebuilder)); positional initializers remain supported. The builder uses `analogRead(callback)` and `analogWrite(callback)` for analogue input and output; the descriptor fields and wire commands are unchanged.

- Return true if the resource is successfully registered.
- Return false for an active controller, null or invalid name, duplicate name, invalid descriptor or exhausted registry capacity. Leave the existing registrations unchanged.
- Preserve registration order for discovery. Derive the protocol capability mask from the non-null callbacks and supported modes, rather than storing a second independent capability declaration.
- Do not execute callbacks, inspect hardware or allocate dynamic memory.

The descriptor and its null-terminated name string must remain valid and immutable for the lifetime of the controller; statically allocated const descriptors are recommended. PinBridge may retain a non-owning pointer to the descriptor. The optional context pointer is passed unchanged to each callback; its referenced object must remain valid for as long as the registration is used. Callbacks may ignore a null context if no per-resource object is needed. Several resources can use the same callback functions with different contexts.

Registrations are bounded by a build-time resource capacity. The default is eight resources; override `PINBRIDGE_RESOURCE_CAPACITY` (1–255) with a compiler definition consistently for the library and sketch. These capacities are provisional, subject to memory and stack measurements. The implementation does not allocate storage for every physical pin on the board. The registry persists across `end()` and a subsequent `begin()`. Replacing or removing resource registrations dynamically is not part of this API.

## 5. Provider callbacks and resource state

### 5.1 Callback contracts

Calls execute synchronously from the regular `update()` call in sketch context. The controller validates the complete protocol request, session, name, argument ranges, capabilities and reply capacity before dispatching exactly one callback. Discovery and lifecycle operations never execute any callback.

| Descriptor member | Arguments (after context) | Contract |
|---|---|---|
| `configure` | `ResourceMode mode, bool initial` | Configure a declared mode; initial is the requested output level (default false), ignored for input modes. |
| `read` | `bool& value` | Return the resource's current logical digital value on success. |
| `write` | `bool value` | Apply the requested logical digital level. |
| `analog` | `uint16_t& value` | Return a value normalized to 0–1023 on success. |
| `pwm` | `uint8_t duty` | Apply a normalized analogue-output value in the range 0–255; the provider need not implement PWM. |
| `release` | none | Execute the provider's explicitly defined per-resource cleanup. |

All callbacks return `ResourceStatus`. On success, read callbacks must assign their output reference; on failure the output is ignored. The protocol encodes digital values as CBOR integers 0 or 1, not CBOR booleans. Mode enum values correspond to the protocol, not the native Arduino constants. The local `ResourceModeMask` bits select supported modes; they are translated into the distinct wire capability bits specified in [PROTOCOL.md](PROTOCOL.md).

The callback status codes correspond to the GPIO group-specific error codes in PROTOCOL.md: `Ok` produces success. `Unsupported`, `BadMode`, `BadValue`, `NotConfigured`, `WrongMode`, `Failed` and `Busy` report provider-specific failures. BAD_RESOURCE is produced by the dispatcher, not a callback; code 2 is reserved. An invalid result or unrecognized status is reported as FAILED.

The callback validates current application-specific state and additional value constraints before acting. Callbacks shall be bounded, shall not call back into PinBridge or use its transport, and shall not depend on a host round trip. A slow peripheral should be serviced by the sketch independently; its callback can return a cached result or BUSY.

### 5.2 Fixed-function resources

A read-only resource normally has only a READ callback; a fixed output normally has only WRITE (and optionally READ if its application semantics define readback). These resources are initialized locally by the sketch before beginning service. No MODE operation or pin claim is required. A resource can offer independently selected analogue or PWM operations.

PinBridge never calls the Arduino GPIO API itself, not even to implement the default case for an empty registry, and never substitutes one callback for another. A missing callback or undeclared MODE value is rejected with UNSUPPORTED.

### 5.3 Configurable resources

The application may supply a configuration callback when it intentionally permits remote changes of direction or mode. For example, a sketch registering a raw GPIO signal for RPi.GPIO emulation can implement a provider that translates `ResourceMode` into appropriate native pin configuration and stores its own mode and PWM state. The provider validates incompatible operations and coordinates the underlying hardware.

PinBridge does not maintain a shadow copy of the pin's configuration, stop PWM on a WRITE request or initialize a pin on its first READ. If MODE is required before operation, the provider returns `NotConfigured`; if the current mode is unsuitable, it returns `WrongMode`.

### 5.4 Release and ownership

The sketch owns all hardware throughout the controller's lifetime. The optional RELEASE callback specifies application-level cleanup, not an automatic change to input mode, transfer of physical ownership or removal from the registry. The provider must document its behavior, including whether a subsequent MODE is required and whether repeated release is safe.

There is no bulk GPIO RESET or release-all operation. Registration, startup, shutdown, session establishment, discovery, session replacement and communication loss execute no resource callbacks. The sketch can implement explicit cleanup or a fail-safe policy independently, or expose an application service for coordinated operations.

### 5.5 Coordination with the sketch and host

The sketch configures and services its underlying objects on its normal schedule, regardless of host polling. A Debounce object, for example, should be updated regularly in `loop()`; the READ callback returns its stable state without advancing that object's sampling schedule. The same separation applies to filtering, timing, interlocks and application-local state machines.

PinBridge dispatch is cooperative and single-threaded. If the surrounding sketch or an interrupt changes state used by a provider, the provider must handle synchronization and consistency. An application-defined resource can legitimately be changed locally while it is exposed remotely; no exclusive pin claim is implied by registration.

The host may cache descriptors for the session, but it cannot assume resource state remains unchanged or that reconnect restores a previous state. The sketch shall define coordination rules with the host where relevant. Unregistered hardware and peripheral pins remain entirely private to the sketch.

## 6. Using the serial interface

During an active session, the selected transport is exclusively used by PinBridge.

The surrounding sketch shall not:

- Print debug messages or other application text to that port.
- Consume characters from that port using Arduino serial input methods.
- Reconfigure the port's baud rate while PinBridge is active.
- Interfere with any hardware used by the selected transport (including physical UART pins where applicable). The sketch is responsible for not registering providers that would interfere with transport hardware.

Unframed debug output or competing input readers would interfere with protocol synchronization.

A separate debugging interface, if available on another target board, remains an application concern. PinBridge does not require a debugging output stream.

## 7. Sketch examples

These sketches illustrate the v2.0 API; they are not compatible with the former v1.0 GPIO interface. All underlying GPIO access is application code.

### 7.1 Dedicated controller with explicit resources

This example exposes a fixed input named "switch" and an output named "led". The host needs neither physical Arduino pin number.

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

ResourceStatus readSwitch(void*, bool& value) {
  value = digitalRead(2) == HIGH;
  return ResourceStatus::Ok;
}

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor switchResource = {
  "switch", 0, nullptr, readSwitch, nullptr, nullptr, nullptr, nullptr
};

static const ResourceDescriptor ledResource = {
  "led", 0, nullptr, nullptr, writeLed, nullptr, nullptr, nullptr
};

void setup() {
  pinMode(2, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  ready = bridge.registerResource(switchResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

The sketch chooses its own pins and their initialization. The capabilities of "switch" and "led" are READ and WRITE, respectively. Neither needs or supports MODE. The default constructor binds to the selected board's default USB-connected serial adapter, not a GPIO profile.

### 7.2 Exposing a debounced input using GPIOUtils

```cpp
#include <PinBridge.h>
#include <GPIOUtils.h>

PinBridge bridge;
Debounce button(2, INPUT_PULLUP, 25);
bool ready = false;

ResourceStatus readButton(void* context, bool& value) {
  Debounce* input = static_cast<Debounce*>(context);
  value = input->stable();
  return ResourceStatus::Ok;
}

static const ResourceDescriptor buttonResource = {
  "button", 0, nullptr, readButton, nullptr, nullptr, nullptr, nullptr
};

void setup() {
  button.begin();

  ready = bridge.registerResource(buttonResource, &button)
       && bridge.begin();
}

void loop() {
  button.read();

  if (ready) {
    bridge.update();
  }

  // Perform other nonblocking application work here.
}
```

Only the sketch uses GPIOUtils; no change to GPIOUtils and no dependency on it in PinBridge is required. Host READ requests for "button" receive the debounced value, not a direct sample of Arduino pin 2. The application can choose active-low or active-high logical semantics within the callback. Its regular sampling continues even if the host is disconnected.

### 7.3 Exposing an application method

This illustrative sketch registers a method on an application object rather than a GPIO resource. The object remains entirely private to the application; the callback validates and translates the arguments.

```cpp
#include <PinBridge.h>

class Controller {
public:
  void setThreshold(uint16_t value) {
    threshold_ = value;
  }

private:
  uint16_t threshold_ = 0;
};

PinBridge bridge;
Controller controller;
bool ready = false;

ServiceStatus setThreshold(const ServiceRequest& request,
                           ServiceReply&,
                           void* context) {
  uint64_t value;
  if (request.fieldCount() != 1
      || !request.getUInt("value", value)
      || value > 1023) {
    return ServiceStatus::serviceError(256);
  }

  static_cast<Controller*>(context)->setThreshold(
      static_cast<uint16_t>(value));
  return ServiceStatus::ok();
}

static const MethodDescriptor setThresholdMethod = {
  "setThreshold", ServiceWrite
};

void setup() {
  ready = bridge.setApplicationInfo("ThresholdDemo", "1.0.0")
       && bridge.registerMethod(setThresholdMethod, setThreshold, &controller)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

The method's application contract defines a single unsigned integer argument "value" in the range 0–1023, no result fields, and application error 256 for invalid arguments. The host invokes "setThreshold" with that argument. A method returning a value can write it using, for example, `reply.putUInt("value", value)`. No GPIO group is required in this sketch.

### 7.4 Integrated peripheral boards

A sketch using an integrated RF24 module does not have to reserve CE, CSN or SPI pins with PinBridge. Those pins are not exposed unless the sketch explicitly registers resources accessing them. The application may instead register a custom RF24 service with its own command schema. Actual pin selection and contention with transport or application hardware remain application concerns.

## 8. Resource and execution constraints

- Fixed-size request and reply storage, compatible with the board's advertised decoded SMP message capacity (initial target 128 bytes including the SMP header on Nano). Incremental Base64/CRC processing shall avoid retaining a full encoded copy of the message.
- Bounded, compact resource and method registries containing non-owning descriptors, handlers and context references; no per-pin ownership or mode state. Measure combined service, resource and method capacity against the Nano SRAM and stack budgets.
- No dynamic allocation in PinBridge initialization, parsing, CBOR processing, resource, method or service registration or request processing. Use a bounded CBOR reader/writer rather than a tree of heap-allocated values; its internal backend shall be TinyCBOR-Embedded, based on the existing Arduino port (see [PLATFORMS.md](PLATFORMS.md)). Do not expose TinyCBOR types or require its global Arduino wrapper in the public API.
- No unbounded queues, per-request heap allocations, worker threads or background tasks.
- No GPIO or timer configuration, ADC conversion, PWM implementation or hardware state tracking in PinBridge. The resource provider implements any application-specific conversions, timing and hardware settings; the protocol supplies only normalized values and duty arguments.
- Do not use an interrupt service routine to parse commands or dispatch the public API.
- No access to native Raspberry Pi hardware.
- Verify bounded servicing on native USB as well as UART-backed serial. Cooperative Arduino cores (including ESP8266) must retain adequate time for their background processing; do not introduce busy-waits or architecture-specific scheduling into the common parser.

The provisional target is at most 512 bytes of additional static SRAM for PinBridge on the classic Nano, using the default eight-resource, ten-method and four-custom-service capacities; Arduino core, stack and surrounding application are measured separately. The exact SRAM usage and worst-case stack (including dispatcher and callback call depth, with application callback costs accounted for separately) remain to be measured on the actual AVR toolchain and hardware. The API must not depend on any of those details.

## 9. Error handling

Local registration/configuration operations and `begin()` return Boolean success or failure, as documented above. No Arduino-side exceptions or dynamically allocated error objects are required.

Wire protocol failures are reported using SMP v2 error responses in PROTOCOL.md. A named method or custom service handler returns a structured status; it does not build an SMP error envelope or write to the transport.

The public API does not promise that a resource's current electrical state is safe for a particular circuit. Hardware initialization and cleanup, error handling after provider dispatch, and the consequences of a local reset or power loss belong to the provider and sketch.

## 10. Deliberately deferred API features

The initial Arduino API does not expose:

- Public low-level parser callbacks, arbitrary unregistered commands or direct calls into non-exported application functions.
- Built-in timing, edge-event, debouncing or watchdog configuration; these may be provided locally by the sketch.
- Direct SPI, I2C or RF24 transaction methods.
- Built-in physical GPIO adapters, custom pin factories or Raspberry Pi numbering methods.
- An arbitrary `Stream` without the adapter contract, wireless transports, simultaneous controllers, or concurrent access.
- Downloadable or dynamically registered schemas/services and unsolicited notifications. Bounded pre-start service, resource and method registration, application metadata and resource/method enumeration are part of version 2.0.
- Built-in PWM generation, additional wire-level ADC/PWM resolutions and input pull-down modes.

These features may be designed separately when the initial library and its host counterpart are working reliably.
