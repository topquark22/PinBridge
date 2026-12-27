# PinBridge — Arduino Public API

**Status:** Draft, for review before implementation.

This document specifies the proposed Arduino-facing C++ interface for the PinBridge library, a small SMP-compatible server with discoverable services. It complements [REQUIREMENTS.md](REQUIREMENTS.md) and [PROTOCOL.md](PROTOCOL.md). The declarations and sketches below illustrate the proposed API; they are not implementation code.

## 1. Design objectives

- Keep the Arduino API small enough that a dedicated GPIO bridge needs only initialization and a regular update call, while an application can explicitly register its own services without altering the protocol engine.
- Bring up the classic ATmega328P Nano first, and design for the Nano/Uno, XIAO SAMD21, XIAO MG24 and NodeMCU V3 portability targets described in [PLATFORMS.md](PLATFORMS.md).
- Keep the shared controller independent of CPU architecture, the selected Arduino serial class and board-specific GPIO capabilities.
- Allow PinBridge to coexist with an ordinary Arduino application without taking ownership of unrelated pins.
- Use native Arduino pin numbers and constants in the C++ API. Raspberry Pi numbering and mapping belong exclusively to PyPinBridge.
- Delegate ordinary application-local GPIO operations to the existing Arduino API rather than duplicating `pinMode()`, `digitalRead()`, `digitalWrite()`, `analogRead()` and `analogWrite()`.
- Avoid dynamic allocation in the controller, SMP framing, CBOR decoding/encoding, service registry and reply buffering.
- Do not require GPIOUtils or any other additional Arduino library for the initial release.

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
using ServiceHandler = ServiceStatus (*)(const ServiceRequest& request,
                                        ServiceReply& reply,
                                        void* context);

class PinBridge {
public:
  PinBridge();
  explicit PinBridge(PinBridgeTransport& transport);

  bool begin(unsigned long baud = 115200);
  void update();
  void end();

  bool setApplicationInfo(const char* name, const char* version);
  bool enableGPIO(bool enabled);
  bool registerService(const ServiceDescriptor& descriptor,
                       ServiceHandler handler,
                       void* context = nullptr);

  bool reservePin(uint8_t pin);
  bool unreservePin(uint8_t pin);
  bool isReserved(uint8_t pin) const;
  bool isClaimed(uint8_t pin) const;

  bool releasePin(uint8_t pin);
  void releaseAll();

  PinBridge(const PinBridge&) = delete;
  PinBridge& operator=(const PinBridge&) = delete;
};
```

There are three groups of public functionality:

- **Lifecycle:** initialize the SMP server, service incoming requests, and stop it.
- **Service configuration:** declare application identity, enable the optional GPIO service and explicitly register additional SMP command groups before initialization.
- **Pin ownership:** reserve pins for the surrounding sketch, inspect claims, and release pins controlled by PinBridge.

A dedicated bridge normally needs only `begin()` and `update()`.

## 3. Lifecycle API

### 3.1 Constructors

```cpp
PinBridge();
explicit PinBridge(PinBridgeTransport& transport);
```

Bind the controller to the selected board's default USB-connected serial adapter, or to an explicitly supplied compatible transport adapter. The default resolves to the board's supported `Serial` interface, whether UART-backed or native USB CDC. The board profile is selected explicitly at build time using the Arduino board configuration. An unsupported or ambiguous board selection shall fail at build time rather than defaulting to the Nano.

The constructor shall:

- Bind the selected byte transport and board profile.
- Initialize the controller's internal configuration and inactive state.
- Establish the fixed board reservations and the selected transport's reservations.
- Not start serial communication, configure application GPIO, or send a protocol message.

PinBridge does not own the lifetime of an explicitly supplied transport object. The referenced object must outlive the controller.

The initial byte transport adapter contract shall include initialization and shutdown, bounded nonblocking reads and writes (including partial writes and transmit backpressure), and the selected transport's permanent GPIO reservations. The adapter shall preserve the ordered byte stream and report initialization failure. SMP serial framing, Base64, CRC and bounded fragment reassembly belong to a separate transport/framing layer, not the GPIO handler; future packet-oriented SMP adapters may use the appropriate published transport specification. Native USB CDC and UART-backed `Serial` need not derive from the same concrete class; Arduino `Stream&` alone does not guarantee initialization or nonblocking writes. The final adapter type and method signatures remain implementation-design decisions; the declaration above is a proposed extension seam, not an implemented interface. A default statically allocated adapter shall suffice for a dedicated bridge on each supported board.

Multiple PinBridge instances competing for the same serial port or physical GPIO pins are not supported. The object is non-copyable.

### 3.2 begin()

```cpp
bool begin(unsigned long baud = 115200);
```

Initialize PinBridge and start its SMP server.

- The version 1.0 supported baud rate is 115200. Both `begin()` and `begin(115200)` select it. Other baud rates are outside the initial API contract and shall be rejected.
- Return `true` if the controller was successfully initialized locally.
- Return `false` if the controller is already active, the requested baud rate is unsupported or the selected adapter/profile cannot initialize safely. A failed call shall not disturb an existing active controller.
- Start the selected transport adapter; use the protocol's 8N1 serial configuration for UART-backed transports. Native USB CDC must not wait indefinitely for the host to open the port.
- Clear framing, CBOR, transaction, session and reply state; initialize an empty set of claimed GPIO pins.
- Validate the board profile, registered group IDs, descriptors and resource capacity before activating the server.
- Preserve application pin reservations established before initialization.
- Activate the standard SMP echo, parameter and enumeration handlers, the PinBridge metadata/session group and explicitly enabled or registered services. Do not send unsolicited startup text or a READY notification.
- Do not claim or drive any general-purpose GPIO pin merely because the library has started.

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

Individual hardware operations, such as an ADC conversion, may execute synchronously for their normal bounded execution time. The method is cooperative, not a hard real-time scheduler.

If called before a successful `begin()` or after `end()`, `update()` shall have no effect.

The application shall not call this method from an interrupt service routine, recursively, or concurrently with another operation on the same instance. The surrounding sketch must service it frequently enough to avoid exhausting the transport receive buffer. PinBridge cannot guarantee against incoming data loss if the application spends an excessive period away from `update()`.

### 3.4 end()

```cpp
void end();
```

Stop the controller and shut down its selected transport adapter.

- Release all GPIO pins still claimed by PinBridge.
- Preserve reserved and unclaimed application pins.
- Discard incomplete frames, pending replies and the active session token.
- Stop the serial interface and mark the controller inactive.
- Preserve the configured application reservations, application identity, GPIO enablement and registered services, allowing the same instance to be initialized again.

Calling `end()` on an inactive controller has no effect.

This is a local lifecycle operation, not a serial protocol command. It does not promise delivery of a final reply to the host; the surrounding sketch should coordinate shutdown with the host first. The nonblocking servicing guarantee applies to `update()`, not to the underlying transport shutdown operation.

The application must call `end()` before destroying or reusing an active controller. The expected Arduino usage is a statically allocated instance with sketch lifetime.

### 3.5 Service configuration

The default dedicated bridge enables GPIO and advertises a default application identity. Before begin(), the sketch may set its own application name/version, omit GPIO if not needed, and register custom service groups. These operations return false on invalid data, identifier collision, exhausted capacity or an active controller; a failed operation leaves existing configuration unchanged. A successful call does not configure hardware. The registered descriptor, name strings, callback and optional context shall remain valid until the controller is destroyed. No dynamic registration or arbitrary remote invocation of Arduino functions is permitted. See [EXTENSIONS.md](EXTENSIONS.md) for the descriptor, callback and payload contracts. Service registrations remain separate from pin reservations.

## 4. Pin identifiers

The Arduino API accepts native Arduino numeric pin identifiers using `uint8_t` for the initial targets. The board profile shall validate the native range; it must not assume consecutive pin numbers or use a raw native number as an unchecked ownership-array index. A future platform requiring a wider native identifier may extend the public pin type deliberately rather than truncate it. The standard Nano's constants `A0` through `A7` may be passed where appropriate.

For example:

- `reservePin(10)` reserves the physical Nano pin D10.
- `reservePin(A4)` reserves the physical Nano pin A4.

These are C++ pin identifiers, not protocol strings. The wire protocol uses discovered logical numeric identifiers from the selected board profile. Labels (D0–D13 and A0–A7 on the classic Nano) are descriptive metadata, not wire command tokens. PinBridge translates logical identifiers into native Arduino pin identifiers internally. On boards with both digital and analogue labels for the same pad, both valid native constants shall resolve to the same ownership record. Native pin numbers need not match the printed D-label (for example, NodeMCU D1 is GPIO5).

The following rules apply to the standard Nano:

| Pins | Reservation API | Claim / release API |
|---|---|---|
| D0, D1 | Permanently reserved | Cannot be claimed or released |
| D2–D13 | Supported | Supported |
| A0–A5 | Supported | Supported |
| A6, A7 | Supported | Analogue-only; not claimed or released as digital GPIO |

The library validates identifiers against the target board's supported pins and distinguishes digital capability, ADC, hardware PWM, pull-up capability and permanent reservations. A raw integer that does not correspond to a supported pin is invalid. The backend shall provide the board-specific mapping and hardware operations defined in PLATFORMS.md; ownership and validation remain common.

PinBridge shall not map Raspberry Pi BCM numbers or header positions in its Arduino API.

## 5. Pin ownership

### 5.1 Ownership states

A digital-capable pin has one of three mutually exclusive ownership states:

| State | Meaning |
|---|---|
| Unclaimed | PinBridge currently has no control over the pin. It may be claimed by a subsequent valid host MODE command unless reserved. |
| Claimed | A valid MODE command has configured the pin, and PinBridge controls its GPIO mode and associated output state. |
| Reserved | The pin is unavailable to host GPIO operations, either permanently or at the surrounding application's request. |

Ownership is a software concept. It does not imply a particular physical voltage level or electrical direction.

In particular, an unclaimed pin is not necessarily high-impedance: the surrounding sketch may have configured it as an output. PinBridge shall not change unclaimed or reserved pins during initialization, RESET or shutdown merely to enforce an assumed electrical default.

An analogue-only pin (for example, Nano A6/A7 or NodeMCU A0) is either available for ADC sampling or reserved. It never acquires a persistent digital GPIO claim.

A reservation protects a pin against PinBridge commands. It does not configure the hardware, override other Arduino libraries, or provide electrical protection.

### 5.2 reservePin()

```cpp
bool reservePin(uint8_t pin);
```

Mark an available pin as reserved for the surrounding application.

- Return `true` when the pin is successfully reserved or is already reserved.
- Return `false` for an invalid identifier or a pin currently claimed by PinBridge.
- Do not alter the pin's electrical configuration or output value.
- Reject any subsequent host GPIO operation on a reserved pin with the group-specific SMP error RESERVED_PIN. The pin descriptor reports the current reservation.

Reservations can be established before `begin()` and may also be changed later while the controller is active. A reservation can only be acquired for an unclaimed pin.

On the classic Nano's default interface, D0 and D1 are permanently reserved. On other boards the profile and selected transport define the permanent reservations. Calling `reservePin()` for a recognized permanently reserved pin is successful but has no additional effect.

### 5.3 unreservePin()

```cpp
bool unreservePin(uint8_t pin);
```

Remove an application reservation and make the pin available for a future host command.

- Return `true` when an application reservation is removed or the valid pin has no application reservation.
- Return `false` for an invalid identifier, a permanently reserved pin, or a claimed pin.
- Do not alter the pin's electrical configuration.

Removing a reservation does not claim the pin on behalf of PinBridge. The host must subsequently issue MODE before any ordinary digital I/O operation, or ANALOG for an available analogue-only pin.

The surrounding sketch shall stop using a pin before removing its reservation.

### 5.4 isReserved()

```cpp
bool isReserved(uint8_t pin) const;
```

Report whether the pin is permanently or application-reserved.

Return `false` for an invalid pin. An unreserved result does not imply that an identifier is valid or that the pin is available for every operation. A reservation query does not read or change the hardware.

### 5.5 isClaimed()

```cpp
bool isClaimed(uint8_t pin) const;
```

Report whether PinBridge currently controls the pin as a result of an accepted MODE command.

Return `false` for an unclaimed, reserved, invalid or analogue-only pin. This method reports library ownership, not the hardware registers or mode.

### 5.6 releasePin()

```cpp
bool releasePin(uint8_t pin);
```

Locally release one digital-capable pin controlled by PinBridge. This has the same GPIO ownership and electrical semantics as the GPIO service's RELEASE operation.

For a claimed pin:

- Stop PWM generated by PinBridge, if applicable.
- Disable its output drive and internal pull-up.
- Return it to ordinary INPUT (high-impedance) mode, as far as the hardware permits.
- Remove the PinBridge claim.

Return `true` when an available digital pin was released or was already unclaimed. An already unclaimed pin shall be left electrically unchanged. Return `false` for an invalid, reserved or analogue-only pin.

This local method does not generate a serial reply or unsolicited notification.

### 5.7 releaseAll()

```cpp
void releaseAll();
```

Release every digital GPIO pin currently claimed by PinBridge, with the same electrical and ownership semantics as `releasePin()`. This is the local equivalent of the GPIO service's logical RESET operation.

Do not alter unclaimed pins, permanent reservations or application reservations. The transport, protocol session and other services remain active, and the parser is not reset merely because pins have been released.

This local method does not generate a protocol response or unsolicited notification. It does not reboot the microcontroller.

### 5.8 Coordination with the host

The host may cache GPIO state. If the surrounding sketch changes reservations or releases claimed pins through the local API while the protocol is in use, version 1.0 provides no unsolicited notification of the change. A new pin descriptor query reports current reservations but does not report the pin's entire electrical state.

The sketch shall therefore coordinate any local transfer of ownership with the host. The simplest arrangement is to establish reservations before `begin()` and leave them unchanged while the host is using PinBridge.

To take over a previously claimed pin, the host can issue RELEASE and complete its transaction. The sketch may then reserve the pin before configuring it locally. If the sketch instead performs the release locally, it must arrange that the host is quiescent and will discard the affected cached state. No other `update()` call should interleave the local release and reservation.

An attempted host command against an unavailable pin will still receive the applicable protocol error. The ownership API is not a multi-client arbitration mechanism.

## 6. Using the serial interface

During an active session, the selected transport is exclusively used by PinBridge.

The surrounding sketch shall not:

- Print debug messages or other application text to that port.
- Consume characters from that port using Arduino serial input methods.
- Reconfigure the port's baud rate while PinBridge is active.
- Use any GPIO or other resources reserved for the selected transport (including physical UART pins where applicable).

Unframed debug output or competing input readers would interfere with protocol synchronization.

A separate debugging interface, if available on another target board, remains an application concern. PinBridge does not require a debugging output stream.

## 7. Sketch examples

### 7.1 Dedicated GPIO controller

A dedicated Nano should require only a small sketch:

```cpp
#include <PinBridge.h>

PinBridge bridge;

void setup() {
  bridge.begin(115200);
}

void loop() {
  bridge.update();
}
```

The default constructor binds the instance to the selected board profile's default USB-connected serial adapter. The same dedicated sketch shall be usable on all supported targets. The baud argument may be omitted. The return value of `begin()` can be checked by an application that needs to handle initialization failure.

### 7.2 Sharing the Nano with an Arduino application

Suppose the surrounding sketch uses the onboard LED and does not want the host to manipulate its pin.

```cpp
#include <PinBridge.h>

PinBridge bridge;

void setup() {
  bridge.reservePin(LED_BUILTIN);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  bridge.begin();
}

void loop() {
  bridge.update();

  // Perform other nonblocking application work here.
}
```

PinBridge shall reject any host MODE or I/O request for the reserved LED pin. A logical GPIO RESET shall not change its state or reset any registered service.

### 7.3 Integrated peripheral boards

A sketch using an integrated RF24 module wired with CE on D10 and CSN on D9 may reserve its peripheral pins (including the SPI signal pins) before starting PinBridge:

```cpp
bridge.reservePin(10);
bridge.reservePin(9);
bridge.reservePin(11);
bridge.reservePin(12);
bridge.reservePin(13);
```

This is an example of ownership, not a requirement to implement RF24 or SPI transactions in protocol version 1.0. Actual reservations must match the board's wiring and the other peripherals used by the sketch.

## 8. Resource and execution constraints

- Fixed-size request and reply storage, compatible with the board's advertised decoded SMP message capacity (initial target 128 bytes including the SMP header on Nano). Incremental Base64/CRC processing shall avoid retaining a full encoded copy of the message.
- Compact per-pin ownership and configuration state.
- No dynamic allocation in PinBridge initialization, parsing, CBOR processing, service registration or request processing. Use a bounded CBOR reader/writer rather than a tree of heap-allocated values; its internal backend shall be TinyCBOR, using the existing Arduino port as a starting point (see [PLATFORMS.md](PLATFORMS.md)). Do not expose TinyCBOR types or require its global Arduino wrapper in the public API.
- No unbounded queues, per-request heap allocations, worker threads or background tasks.
- No changes to global Arduino timer configuration simply to implement a PWM frequency request; version 1.0 supports standard hardware PWM duty only. A backend shall not silently substitute software PWM or change shared analogue/PWM resolution settings; it must know the effective settings and perform the protocol conversion, or reject the unsupported operation.
- Do not use an interrupt service routine to parse commands or dispatch the public API.
- No access to native Raspberry Pi hardware.
- Verify bounded servicing on native USB as well as UART-backed serial. Cooperative Arduino cores (including ESP8266) must retain adequate time for their background processing; do not introduce busy-waits or architecture-specific scheduling into the common parser.

The provisional target is at most 512 bytes of additional static SRAM for PinBridge with its GPIO service on the classic Nano; Arduino core, stack and surrounding application are measured separately. The exact SRAM usage, private data representation, TinyCBOR integration, parser organization and source-file layout will be determined and measured during implementation. The API must not depend on any of those details.

## 9. Error handling

Local ownership operations and `begin()` return Boolean success or failure, as documented above. Local state queries return Boolean results. No Arduino-side exceptions or dynamically allocated error objects are required.

Wire protocol failures are reported using SMP v2 error responses in PROTOCOL.md. A custom service handler returns a structured status; it does not build an SMP error envelope or write to the transport.

The public API does not promise that a pin's current electrical state is safe for a particular circuit. In particular, releasing an output to high impedance may activate or deactivate external circuitry depending on its construction.

## 10. Deliberately deferred API features

The initial Arduino API does not expose:

- Public low-level parser callbacks, arbitrary unregistered commands or direct calls into non-exported application functions.
- Timing, edge-event, debouncing or watchdog configuration.
- Direct SPI, I2C or RF24 transaction methods.
- Custom pin factory or Raspberry Pi numbering methods.
- An arbitrary `Stream` without the adapter contract, wireless transports, simultaneous controllers, or concurrent access.
- Downloadable or dynamically registered schemas/services and unsolicited notifications. Bounded service registration and discovery, board profile metadata and pin capability enumeration are part of version 1.0.
- Software PWM, additional ADC/PWM resolutions and input pull-down modes.

These features may be designed separately when the initial library and its host counterpart are working reliably.
