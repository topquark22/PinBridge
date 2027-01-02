# PinBridge — SMP Protocol Profile

**Status:** Interface v2.0 implemented; native, independent interoperability, AVR build and physical test results are recorded by release in [Validation](../docs/VALIDATION.md).

**Private service contracts:** GPIO 2.0, metadata 2.0, named methods 1.0 (SMP v2; library releases are independent). See [Versioning and compatibility](../docs/COMPATIBILITY.md).

This document specifies the wire interface between the PinBridge Arduino library and a host such as PyPinBridge. This revision supersedes the implemented v1.0 physical-pin GPIO contract with an explicitly registered, callback-based resource contract. It is an incompatible change to the private GPIO and metadata interfaces, not to SMP itself. A host must check the private service versions before using this interface; the former physical-pin contract is not implemented by this revision.

PinBridge adopts the [MCUmgr Simple Management Protocol (SMP)](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html), the [SMP transport specification](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_transport.html), [CBOR (RFC 8949)](https://www.rfc-editor.org/rfc/rfc8949.html) and [CDDL (RFC 8610)](https://www.rfc-editor.org/rfc/rfc8610.html). These specifications are authoritative for the envelope, standard commands, transport and data encoding. This document defines the supported subset and proposed PinBridge-specific services, not a new wire protocol.

## 1. Design principles

- Keep the implementation small enough for a classic ATmega328P Nano; no full MCUmgr stack, RTOS or dynamic allocation is required.
- Treat GPIO as one of several discoverable, independently versioned services. A sketch may also register individually named application methods, independently of GPIO or custom SMP groups. Only resources and application methods explicitly registered by the sketch are exposed; PinBridge performs no direct GPIO access.
- Keep the protocol independent of MCU architecture, native Arduino pin numbers, native serial classes and Raspberry Pi BCM/BOARD numbering.
- Use standard SMP framing, transaction correlation and errors. Use bounded CBOR maps for PinBridge service requests and responses.
- Support one outstanding request at a time. Validate the complete message, command, parameters, session and declared capabilities before dispatch. The registered provider validates any application-specific state before performing a mutation.
- Keep hardware timing on the controller. A serial round trip is not a real-time GPIO operation.

## 2. Serial transport and framing

Version 2.0 retains the documented SMP UART/serial (console-framed) transport over USB, either through an external USB-to-UART bridge or native USB CDC.

| Parameter | Initial value |
|---|---|
| UART baud rate | 115200 |
| Data bits / parity / stop bits | 8 / none / 1 |
| Flow control | None |
| Framing | SMP serial start/continuation markers, Base64 fragments and LF |
| Integrity | SMP CRC16 |
| Maximum decoded SMP message on Nano | 128 bytes (8-byte SMP header + up to 120-byte CBOR payload) |
| Outstanding requests | 1 |

Native USB CDC may ignore UART line settings. The serial framing is the same. The official transport specification defines the start/continuation markers, fragmentation limit, total length and CRC calculation, including the two-byte length and two-byte CRC outside the SMP message. Do not invent additional frame fields or use raw unframed SMP for the initial serial transport.

The receive path shall consume fragments incrementally, enforce the configured decoded message limit before storing data, and validate the entire packet, including CRC and exact header/payload length, before dispatch. Fragment length, cumulative length, Base64 decoding, padding and assembly time shall be bounded. Corrupt, truncated or oversized frames shall be discarded and the parser shall recover at a subsequent valid start marker; no partial command may execute. A valid complete request whose response will not fit shall be rejected using the standard SMP message-size error where a response is possible.

The buffer limit is a PinBridge resource policy, not a new SMP framing limit. The initial Nano target is 128 bytes for the SMP message, with separate framing scratch space for the length and CRC as necessary. Larger targets may advertise larger bounded capacities. Verify interoperability at exact boundaries with the independent host client (including any conservative allowance for framing bytes made by that client). The maximum size of a serial fragment is independent of the device's total SMP message capacity.

No arbitrary serial debug text shall share the selected bridge port. Bootloader text or noise may still precede a valid response. The parser shall not interpret it as an application command.

## 3. SMP requests, responses and transactions

### 3.1 Envelope

Use SMP version 2 (the encoded version field is 1). Its header is eight bytes:

| Field | Size |
|---|---:|
| Reserved bits, version and operation | 1 byte |
| Flags | 1 byte |
| Payload length | 2 bytes |
| Group ID | 2 bytes |
| Sequence number | 1 byte |
| Command ID | 1 byte |

Multi-byte header fields use network byte order. Reserved bits and flags are zero. Read requests use operation 0, read responses 1, write requests 2 and write responses 3. SMP defines their precise encoding and matching rules.

Each request has an 8-bit sequence number allocated by the host. The response echoes it, the group and command IDs, and uses the matching response operation. The host verifies all of these fields and the version before accepting a reply. Sequence numbers wrap as specified by SMP; they are not deduplication keys or proof of exactly-once execution.

The host shall allow only one outstanding request across all services. No automatic retransmission of a potentially executed mutation is permitted. The server need not retain a transaction history.

### 3.2 Payloads and errors

PinBridge private groups use a single CBOR map per request and response, including an empty map when no fields are required. Standard SMP groups use their published payload contracts unchanged. CBOR map examples in this document are diagnostic notation; JSON text is never transmitted.

Use the standard SMP v2 error conventions: top-level `rc` for a nonzero standard management error and `err` containing the group ID and nonzero group-specific return code for private service errors. A successful response omits these error fields. Unknown groups/commands and unsupported versions use the appropriate standard SMP errors. Malformed or corrupted transport frames may be discarded without a response because their request identity is not trustworthy.

For PinBridge-owned groups, reject missing, duplicate, incorrectly typed, out-of-range or unknown request keys before side effects. A future interface version may explicitly permit ignorable extension keys. A host shall tolerate additional documented response fields that do not change the meaning of known fields. Do not deserialize an arbitrary object tree on the microcontroller: use a bounded reader/writer, check lengths and nesting depth, and reject malformed data or trailing items. Required scalar types and bounded sizes are specified by each contract; CBOR integers are not native memory images.

### 3.3 Group allocation

| Group ID | Contract |
|---:|---|
| 0 | Standard SMP OS management subset |
| 10 | Standard SMP enumeration subset |
| 64 | PinBridge GPIO resource service v2 |
| 65 | PinBridge device/session and service metadata v2 |
| 66 | PinBridge named application method service v1 |
| 67–255 | Reserved for future PinBridge-defined service contracts |
| 256–65535 | Application/library-defined groups (local allocation) |

Only registered groups are exposed. Group 64 is present only if at least one GPIO resource has been registered by the sketch; group 66 is present only if at least one application method has been registered; group 65 remains available even when neither kind of registration exists. Groups 64 and above are the SMP application-specific range; these assignments are proposed PinBridge project conventions, not globally allocated SMP group IDs. A library's stable contract identity and interface version are distinct from its numeric group assigned on a device. The sketch must prevent collisions when it composes multiple libraries. See [EXTENSIONS.md](EXTENSIONS.md).

## 4. Startup, discovery and synchronization

### 4.1 Standard SMP commands

The initial server implements the following published commands. Refer to [OS management group 0](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_groups/smp_group_0.html) and [enumeration group 10](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_groups/smp_group_10.html) for exact payloads and result/error formats.

| Group | Command ID | Operation | Meaning |
|---:|---:|---|---|
| 0 | 0 | read/write | Echo a bounded text string (request `d`, response `r`). |
| 0 | 6 | read | Communication parameters, including `buf_size` and `buf_count`. |
| 10 | 0 | read | Number of supported groups. |
| 10 | 1 | read | List group IDs if the response fits. |
| 10 | 2 | read | Retrieve one group ID by index, enabling bounded enumeration. |
| 10 | 3 | read | Optional group details; only expose if implemented within the resource budget. |

An empty CBOR map is sent for standard commands that require no argument. The server reports its supported buffer capacity and bounded transaction resources; the proposed Nano target reports `buf_size: 128` and `buf_count: 1`, subject to the interoperability checks in Section 2. It shall not imply support for pipelining. If group-list or details results would exceed the maximum response, use the standard message-size error and let the host retrieve individual IDs. Group order is stable within a running server instance. Only groups with registered handlers are listed.

The initial implementation does not register standard reset, firmware upload, filesystem, shell, raw memory, or other OS management commands. Group 0 support means the listed subset only.

### 4.2 PinBridge metadata (group 65)

Read commands discover a device and its service contracts. Write command 3 establishes a logical application session. Metadata commands 0–2 and the standard SMP commands do not require a session.

| ID | Operation | Request map | Success response map |
|---:|---|---|---|
| 0 | read | `{}` | `{"arch":"AVR","lib":"1.2.1"}` |
| 1 | read | `{}` | `{"app":"PinBridge","appver":"1.2.1"}` (default) |
| 2 | read | `{"group":64}` | `{"name":"org.pinbridge.gpio","major":2,"minor":0}` |
| 3 | write | `{"sid": h'0123456789ABCDEF'}` | `{"sid": h'0123456789ABCDEF'}` |

The group metadata command returns a stable private service contract name and independent interface version for the specified registered private group. Standard groups use the published SMP contracts; no private version identity is invented for them. Unknown groups produce an explicit error.

The metadata contract is `org.pinbridge.metadata`, version 2.0. Command 2 retains its existing request and response shape, including when queried for group 65 itself. The host checks that contract before reading device information or establishing a session. Group 64 retains the identity `org.pinbridge.gpio`, but requires major version 2. There is no automatic translation from the v1 numeric pin contract to v2 named resources.

Device information provides the architecture (`arch`, informational only) and library version. No board profile, profile revision, pin table, physical pin count or native pin numbers are part of the resource contract. The architecture string may be "unknown" where the build does not provide a recognized architecture. The sketch's application identity and version, together with resource names and capabilities, describe the interface relevant to a host. None of these fields identifies or authenticates a unique physical device.

The `lib` version identifies the PinBridge library release and is informational rather than a host library version requirement. The application name/version are declared by the sketch (defaulting to PinBridge and the firmware library version when not explicitly set). These are separate from the encoded SMP version and private service major/minor versions. A major-version mismatch shall be rejected unless explicitly supported. A host accepting a newer minor version shall use only its known compatible command and field semantics.

Illustrative CDDL for the metadata payloads:

```cddl
empty = {}
session-id = bstr .size 8
group-id = 0..65535
version-component = 0..65535
short-text = tstr .size (1..24)
service-name = tstr .size (1..40)

device-info = {
  "arch": short-text,
  "lib": short-text
}
application-info = {
  "app": short-text,
  "appver": short-text
}
service-info-request = {"group": group-id}
service-info = {
  "name": service-name,
  "major": version-component,
  "minor": version-component
}
session = {"sid": session-id}
```

Contract names should use a project-controlled namespace (for example reverse DNS) and are stable across group assignments. The lengths above are UTF-8 byte limits; the architecture and contract identifiers use ASCII. Payloads must fit the advertised packet capacity; none is an unbounded descriptor.

### 4.3 Session establishment and reset detection

SMP does not require a controller startup announcement. Do not send unsolicited ASCII READY messages.

The host shall:

1. Open and configure the serial connection, allowing for bootloader delay, DTR-induced reset or native USB reenumeration.
2. Discard stale input and incomplete framing state, and perform a standard echo with a fresh host-generated random 16-hex-digit string. Only an exact echo with matching SMP header fields completes this synchronization. On reconnect, wait out or reset any partial-fragment assembly as specified in Section 2.
3. Read communication parameters and enumerate supported groups. Query group 65 contract metadata first and verify its version, then read device/application information and check the identities and versions of the required private services.
4. Establish a fresh host-generated eight-byte logical session token using group 65 command 3 (distinct from the echo string). Verify its echoed value.
5. Discover the registered resource descriptors if group 64 is needed. Validate required names and capabilities against the application contract or an explicit host mapping. Issue MODE only for resources requiring and supporting it; fixed-function resources can be used immediately. Discover the registered methods if group 66 is needed, after checking its contract version and the sketch application identity/version. Application method and service discovery do not require a GPIO mapping.

The controller stores the current session token in RAM; no active token exists after startup or a reset. A successful session establishment replaces the previous token without executing any resource or method callbacks or resetting application services. Only one logical host session is supported. All GPIO, named method and custom application group requests carry that token in their CBOR map as `sid`. A valid request with an absent or stale token is rejected without dispatching the operation (see Section 8). Successful private stateful replies echo `sid`; the host verifies it as well as the SMP header. Standard SMP management queries continue to use their published maps.

This is a reset/stale-session detection aid, not an authentication, authorization or replay-protection mechanism. In particular a peer able to send a session-establishment command can replace the token. The serial connection must be under the local host's control. Wireless transports require a separate security/session design.

The next stateful request after reset cannot execute until the host explicitly establishes a new session. The host may not detect a reset at the instant it occurs on UART-backed boards; it shall invalidate cached resource/method descriptors and state on token failure, disconnection or a suspected reset. Recovery never implies that the application or its resources have retained their previous state.

### 4.4 Named application methods (group 66, interface v1.0)

The optional `org.pinbridge.methods` service provides discovery and invocation of individual sketch-defined methods via their names. It requires no custom SMP group or command ID per method and is independent of GPIO resources. Application-specific SMP groups remain available for richer, separately versioned service contracts. See [EXTENSIONS.md](EXTENSIONS.md) for the callback API and execution contract.

A method name follows the same 1–24 ASCII byte syntax as resource names (Section 5), but occupies a separate namespace. A registration declares one invocation operation: SMP read for an operation without application-observable side effects, or SMP write for an operation that may mutate state. The sketch must explicitly declare the supported operation. Method names, order and declared operations are immutable while the server is active. Each registered name has exactly one handler. Discovery does not execute handlers.

| ID | Name | SMP operation | Additional request fields | Additional success fields |
|---:|---|---|---|---|
| 0 | METHOD_COUNT | read | none | `count` |
| 1 | METHOD_INFO | read | `index` | `name`, `ops` |
| 2 | CALL | read or write, as declared | `method`, application argument fields | application result fields |

All requests and successful responses include the usual `sid` field. Count and index have the same bounds and enumeration semantics as GPIO discovery: one descriptor per request, zero-based registration order, no implicit method discovery outside the registry. The `ops` mask is 1 for read or 2 for write; other values are reserved. A host checks the application identity/version and method-specific contract in addition to the group 66 version. Discovery exposes names and operations, not argument or result schemas; those are documented by the sketch.

For CALL, the `method` text key identifies the method, and additional top-level map entries carry named arguments. This reuses the flat bounded CBOR maps and typed request/reply helpers of the application service API. The request view given to the named method handler contains only the argument fields, excluding `sid` and `method`. Successful results contain `sid` plus any result fields written by the handler; no result fields are required for a void method. The keys `sid`, `method`, `rc` and `err` are reserved for protocol use and must not be exposed as method arguments or results. The dispatcher validates the entire bounded map, session, method name, existence and declared operation before dispatch; the method handler validates its documented argument types, keys, ranges and application state before invoking application code. Unknown methods and disallowed operations execute no handler. No remote code, pointer or C++ symbol lookup is permitted.

```cddl
method-name = tstr .size (1..24)
method-count-response = {"sid": session-id, "count": 0..65535}
method-info-request = {"sid": session-id, "index": 0..65535}
method-info-response = {
  "sid": session-id,
  "name": method-name,
  "ops": 1 / 2
}
method-value = int / bool / tstr / bstr
method-call-request = {
  "sid": session-id,
  "method": method-name,
  * tstr => method-value
}
method-call-response = {
  "sid": session-id,
  * tstr => method-value
}
```

The additional map entries must obey the reserved-key rule, duplicate-key rejection, documented method schema and packet bounds. The initial implementation accepts at most 16 total map entries (up to 14 method arguments or 15 result fields, including the common envelope fields) with printable non-space ASCII keys of 1–24 bytes. The initial typed API supports integer, Boolean, bounded text and byte-string values; more complex argument/result types require an explicitly designed extension, not automatic native C++ serialization. METHOD_COUNT uses the session map.

Example CALL (2/write), excluding the SMP header:

- Request: `{"sid":h'0123456789ABCDEF',"method":"setThreshold","value":42}`
- Successful response: `{"sid":h'0123456789ABCDEF'}`

A read method such as "getThreshold" may return `{"sid":h'0123456789ABCDEF',"value":42}`. The host never sends function addresses or numeric method indices to CALL.

The group 66 error code 1 (BAD_METHOD) denotes an unknown method name or descriptor index. Codes 2–255 are reserved for PinBridge. Application-defined method errors may use codes 256–65535, with meanings documented in the method contract; the host interprets them in the context of the invoked method. Malformed request maps, a disallowed SMP operation, oversized messages and other dispatcher failures use standard SMP errors. Argument validation by the handler may return a standard invalid-argument error or a documented method-specific error; stale/missing sessions use group 65 NO_SESSION. All existing timeout, no-blind-replay, message-size and cooperative execution rules apply, including the possibility of a side effect before an application error or lost response.

## 5. Resource identifiers and capabilities

A GPIO resource represents an application-defined logical signal or control, not necessarily one physical pin. It may represent a raw input, a debounced button, an application variable, a calibrated sensor, an output with interlocks or a control implemented using several physical pins. The sketch decides what is exposed and how each operation behaves. No standard board pin table, implicit enumeration of hardware or default GPIO provider exists in PinBridge.

Each resource has a unique case-sensitive name, a string of 1–24 ASCII bytes matching `[A-Za-z0-9][A-Za-z0-9_.-]{0,23}`. Names are stable within the sketch's declared application contract and must not be interpreted as native pin numbers. An application may explicitly choose names such as "D2", but such names have no special protocol meaning. All operation requests identify a resource by its name, never by its enumeration index.

Only resources explicitly registered before `begin()` appear in the GPIO service. The name and capabilities of a registration remain immutable until the server stops. A registration supplies callbacks for exactly the supported operations and declares its supported MODE values, if any. Enumeration and capability discovery invoke no application callbacks. Unregistered resources do not exist in this service, even if corresponding hardware is present. The sketch remains responsible for coordinating aliases or shared physical hardware among its own registrations.

### 5.1 GPIO discovery (group 64)

| ID | Operation | Request | Success response |
|---:|---|---|---|
| 0 | read | `{"sid":...}` | `{"sid":...,"count":2}` |
| 1 | read | `{"sid":...,"index":0}` | `{"sid":...,"name":"button","caps":1}` |
| 1 | read | `{"sid":...,"index":1}` | `{"sid":...,"name":"led","caps":2}` |

The first command returns the number of registered resources. The second returns the descriptor at a zero-based enumeration index, in registration order. Out-of-range indices are errors. Enumeration order and capability masks are stable for the active server instance. The host may cache them for the current session; it must rediscover after reconnect or session loss. There is no reserved flag or physical pin label. Resources not intended for remote access simply are not registered.

Capability mask values for GPIO v2:

| Bit | Value | Meaning |
|---:|---:|---|
| 0 | 1 | READ (digital value) |
| 1 | 2 | WRITE (digital value) |
| 2 | 4 | ANALOG (normalized 10-bit value) |
| 3 | 8 | PWM (8-bit duty) |
| 4 | 16 | MODE INPUT |
| 5 | 32 | MODE INPUT_PULLUP |
| 6 | 64 | MODE OUTPUT |
| 7 | 128 | RELEASE |

All other bits are reserved; a v2.0 server sets them to zero. The bits describe the allowed callback operations and mode values, not physical pin capabilities or current state. A callback may still reject an operation because of the provider's current state. A fixed-function resource need not support MODE or RELEASE. For example, a debounced input has only READ, regardless of its underlying input configuration.

PyPinBridge's ordinary Arduino-facing interface uses resource names directly. An RPi.GPIO compatibility layer translates BCM/BOARD numbers using an explicit application-specific mapping to resource names and checks the discovered capabilities. No mapping is inferred from Arduino pin numbers, the architecture, registration order or the names themselves. An unmapped channel is an error. A host must not simulate successful mode changes on a fixed-function resource; any compatibility treatment of fixed-direction resources must explicitly validate their application-defined semantics without issuing unsupported commands.

## 6. Resource state and ownership

The sketch owns all hardware and resource state. PinBridge stores the registrations and protocol/session state only; it does not track physical pin modes, claims, pulls, output levels, PWM state or reservations. The provider initializes its hardware or application objects, coordinates access with the sketch, and enforces any application-specific mode and state restrictions.

- Discovery, registration, server startup, shutdown, reconnect, session establishment and session replacement never invoke resource callbacks or change resource state.
- Each valid operation dispatches exactly one corresponding registered callback after the complete request, session, resource name, argument fields, capability and response size have been validated.
- A missing callback or undeclared mode is UNSUPPORTED. There are no fallback calls to the Arduino GPIO API and no implicit MODE, WRITE, RELEASE or other provider operation.
- A fixed-function resource may be operational without MODE. A configurable resource may require MODE before specific operations; its provider checks and reports this requirement.
- A provider may produce a current application value rather than sampling a physical input on demand. For example, its READ callback can return the most recent stable value maintained by a debounce object in the sketch's regular loop.
- The provider is responsible for hardware safety, timing, transitions, interlocks and any fail-safe or cleanup policy. PinBridge cannot guarantee a safe electrical state or define a universal safe state on loss of communication or power.

Callbacks execute cooperatively in the sketch's call to `update()`, not in an interrupt or a background thread. See [ARDUINO_API.md](ARDUINO_API.md) for registration and callback contracts.

## 7. GPIO command reference (group 64, interface v2.0)

The command names below are descriptive, not ASCII wire tokens. All operations are addressed using the SMP group/command ID and operation field. Each request includes `sid`; each successful reply includes the same `sid`. For readability, the following table omits that common field.

| ID | Name | SMP operation | Additional request fields | Additional success fields |
|---:|---|---|---|---|
| 0 | RESOURCE_COUNT | read | none | `count` |
| 1 | RESOURCE_INFO | read | `index` | `name`, `caps` |
| 2 | MODE | write | `name`, `mode`, optional `value` | none |
| 3 | READ | read | `name` | `value` |
| 4 | WRITE | write | `name`, `value` | none |
| 5 | ANALOG | read | `name` | `value` |
| 6 | PWM | write | `name`, `duty` | none |
| 7 | RELEASE | write | `name` | none |
| 8 | Reserved (former RESET) | — | — | — |

The field `mode` is a numeric enum: 0 = INPUT, 1 = INPUT_PULLUP, 2 = OUTPUT. Digital values are integer 0 or 1, not arbitrary truthy values. No negative, floating-point or out-of-range numeric argument is accepted. The legacy `pin` key is not valid for any v2 request.

### 7.1 MODE

Ask a resource's explicitly registered configuration callback to select a supported logical mode.

| Mode | Meaning |
|---|---|
| INPUT | Input; where backed by a configurable physical pin, disable internal pulls. |
| INPUT_PULLUP | Input with pull-up semantics. |
| OUTPUT | Output with an explicit initial logical value; defaults to 0. |

The optional initial value is allowed only for OUTPUT and must be 0 or 1. A provider advertising these modes must implement their specified semantics. It is responsible for validating state, preparing output levels before enabling hardware output drive when feasible, and coordinating any existing PWM or other activity. PinBridge does not change a resource's state itself or guarantee glitch-free electrical transitions. There is no INPUT_PULLDOWN mode in v2.0.

### 7.2 READ

Return the registered READ callback's digital result as 0 or 1. Its meaning is defined by the application resource: it may represent the sampled input, a filtered/debounced signal, or a logical application state. A provider may reject READ in an unsuitable mode, including an active PWM state if relevant. READ shall not implicitly change a resource's mode or disturb its output waveform.

### 7.3 WRITE

Pass the requested logical level to the registered WRITE callback. The provider decides how to apply the value, subject to the published application contract, and rejects any disallowed state or transition. A fixed output can support WRITE without supporting MODE. PinBridge does not change direction or disable PWM as a side effect.

### 7.4 ANALOG

Return an unsigned normalized value in the range 0–1023 from the registered ANALOG callback. For a raw Nano ADC provider this may be the ADC count; other providers may normalize a known native range, filter or calibrate the value. The application defines its meaning and full-scale range. PinBridge does not perform ADC conversions, change reference or resolution settings or convert the value to voltage. The provider enforces any mode and sampling constraints.

### 7.5 PWM

Pass a logical 8-bit duty value to the registered PWM callback. A value of 0 denotes zero active duty, 255 denotes full active duty, and 1–254 represents the corresponding fraction of full duty. Electrical polarity, frequency, timing, native resolution and implementation are provider responsibilities. The command does not accept a frequency argument.

PinBridge does not generate PWM, configure timers, call `analogWrite()`, normalize hardware timer values or substitute another output operation. A provider may use hardware PWM, application-managed PWM or another mechanism meeting its published contract. The effect persists according to that contract; the host need not continuously resend the duty value merely to implement PWM timing.

### 7.6 RELEASE

Invoke a resource's optional RELEASE callback. The application contract defines cleanup, any state transition and whether multiple RELEASE requests are idempotent. RELEASE does not remove the registration. A provider may require MODE again before a subsequent operation.

There is no implicit electrical state associated with RELEASE: it is not necessarily a high-impedance input or a low output. A resource without RELEASE returns UNSUPPORTED. The host obtains individual acknowledgements for any requested cleanup.

### 7.7 Former RESET command

Command 8 is reserved and is not implemented in the v2 GPIO contract. It returns the appropriate standard unsupported command error. No command implicitly invokes all resource callbacks or resets the sketch. An application requiring coordinated shutdown or reset may expose an explicitly registered custom service with its own contract.

### 7.8 CDDL payload contracts

The following schema describes the proposed private GPIO maps. The command ID selects the appropriate request/response type; no schema text is sent on the wire. Metadata and errors are specified separately.

```cddl
resource-name = tstr .size (1..24)
digital = 0..1
resource-index = 0..65535
gpio-count-response = {"sid": session-id, "count": 0..65535}
gpio-info-request = {"sid": session-id, "index": resource-index}
gpio-info-response = {
  "sid": session-id,
  "name": resource-name,
  "caps": 0..65535
}
gpio-mode-request = {
  "sid": session-id,
  "name": resource-name,
  "mode": 0..2,
  ? "value": digital
}
gpio-resource-request = {"sid": session-id, "name": resource-name}
gpio-write-request = {"sid": session-id, "name": resource-name, "value": digital}
gpio-pwm-request = {"sid": session-id, "name": resource-name, "duty": 0..255}
gpio-digital-response = {"sid": session-id, "value": digital}
gpio-analog-response = {"sid": session-id, "value": 0..1023}
gpio-empty-request = session
gpio-ack = session
```

Resource names must also satisfy the ASCII syntax in Section 5. Only MODE OUTPUT permits `value`; that conditional rule, capability and provider-state checks are additional semantic validation. RESOURCE_COUNT uses gpio-empty-request; READ, ANALOG and RELEASE use gpio-resource-request. MODE, WRITE, PWM and RELEASE use gpio-ack. Discovery does not execute provider operations.

## 8. Error codes

Use standard SMP v2 errors (see [management error definitions](https://docs.zephyrproject.org/latest/doxygen/html/group__mcumgr__mgmt__api.html)) for envelope/dispatcher failures, invalid CBOR or argument shape, unsupported group/command/operation, oversized replies, busy state and similar failures. Preserve their published numeric values and response format rather than inventing a second global error vocabulary.

Group-specific errors for the proposed GPIO contract (group 64):

| Code | Symbol | Meaning |
|---:|---|---|
| 1 | BAD_RESOURCE | Unrecognized resource name or descriptor index. |
| 2 | Reserved | Former RESERVED_PIN code; not emitted in v2. |
| 3 | UNSUPPORTED | Operation or mode not declared, or not supported by the provider. |
| 4 | BAD_MODE | Invalid MODE enum. |
| 5 | BAD_VALUE | Invalid field value or combination, or value rejected by the provider. |
| 6 | NOT_CONFIGURED | Provider requires explicit configuration before the operation. |
| 7 | WRONG_MODE | Provider's current state or mode is unsuitable. |
| 8 | FAILED | Provider operation failed or returned an invalid result/status. |
| 9 | BUSY | Provider is temporarily unable to perform the operation. |

For a private stateful command with a missing or mismatched session token, return the group 65 error code 1 (NO_SESSION), including for a GPIO, named method or application service request. For an unknown private service queried through metadata, use standard MGMT_ERR_ENOENT. A group-specific SMP v2 error has the diagnostic form `{"err":{"group":64,"rc":3}}`; the host interprets the pair, not a global numeric code. SMP envelope errors use the standard top-level `rc`.

For GPIO requests, validate transport and header, group/operation/command, CBOR shape and session, resource name syntax and existence, argument values and declared capability, and ensure enough response capacity before dispatch. Return only one error. Invalid requests never execute a callback. The provider validates application-specific state and any further input constraints before side effects. On success, a digital or analogue read must return a value within the corresponding range; an invalid result or unknown callback status maps to FAILED. A callback failure may have side effects; a missing response never proves an operation did not execute.

## 9. Timeouts, communication failures and recovery

Firmware receive and transmit processing shall be bounded and cooperative. A partial message cannot execute, and a stale partial frame shall not prevent recovery. Transmit backpressure and partial writes must not block the application loop.

The host uses configurable timeouts (suggested initial values: 500 ms ordinary request and 5 s startup deadline). On timeout, unexpected reply, reset suspicion or disconnection:

- Report failure and invalidate cached state; an absent acknowledgement does not prove the mutation failed.
- Do not send ordinary commands into an unsynchronized stream and do not automatically replay GPIO or application mutations.
- Reestablish framing/synchronization and repeat echo, parameters, metadata, service checks and fresh session establishment. Discard mismatched response headers or tokens.
- Rediscover registered resource names/capabilities and method names/operations. The application explicitly chooses whether to invoke supported configuration or release callbacks or otherwise reconcile its state.

Session establishment and discovery alone invoke no resource or method callbacks and do not reset application services. A host must not assume a reconnect or an unsuccessful call implies a safe electrical state.

There is no mandatory heartbeat or communication-loss watchdog in v2.0. Resource state may persist after disconnection; reopening a serial port may independently reset the controller. An application-local watchdog or fail-safe policy is the sketch's responsibility, not a built-in GPIO operation.

## 10. Illustrative application session

Suppose a sketch registers a fixed debounced input named "button", a fixed output named "led", an analogue resource named "level" and a configurable resource named "channel" supporting MODE, WRITE and RELEASE. After standard discovery and session establishment with token h'0123456789ABCDEF', the following table illustrates SMP GPIO traffic. Request maps are CBOR diagnostic notation, not wire text. All responses have the matching sequence/group/command and response operation.

| Command | Request | Additional result |
|---|---|---|
| RESOURCE_INFO (1/read) | `{"sid": h'0123456789ABCDEF', "index":0}` | `"name":"button","caps":1` |
| READ (3/read) | `{"sid": h'0123456789ABCDEF', "name":"button"}` | `"value":0` |
| WRITE (4/write) | `{"sid": h'0123456789ABCDEF', "name":"led","value":1}` | none |
| ANALOG (5/read) | `{"sid": h'0123456789ABCDEF', "name":"level"}` | `"value":468` |
| MODE (2/write) | `{"sid": h'0123456789ABCDEF', "name":"channel","mode":2,"value":0}` | none |
| WRITE (4/write) | `{"sid": h'0123456789ABCDEF', "name":"channel","value":1}` | none |
| RELEASE (7/write) | `{"sid": h'0123456789ABCDEF', "name":"channel"}` | none |

Each successful response includes the session token. No MODE is necessary for the fixed button or LED. The host does not need to know whether the button is connected to a Nano pin or derived from another application object. An explicit RPi.GPIO mapping might assign BCM GPIO 17 to "channel"; firmware never interprets the number 17.

## 11. Protocol conformance tests

- Interoperate with an independently implemented SMP client (for example [smpclient](https://pypi.org/project/smpclient/)): standard echo, parameters, enumeration, fragmented messages, SMP v2 errors and private groups.
- Compare encoded headers, CBOR maps and CRC/fragments against independent reference vectors; verify packet-size negotiation and exact maximum/minimum sizes.
- Startup with and without reset; native USB reenumeration; reject unsupported private major versions before resource operations; stale replies and expired sessions.
- Split serial reads; multiple fragments; bad Base64, CRC, lengths, truncation, malformed CBOR, duplicate keys, excess nesting, unknown groups/commands, parser recovery and no callback from an incomplete message.
- Discover only registered resources, with unique names, stable order and exact capability masks. Check name syntax, 1- and 24-byte boundaries, duplicate names, unknown names, out-of-range indices and registry capacity. Omit group 64 when no resources are registered.
- Instrument callbacks to verify that discovery, rejected commands, absent/stale sessions, unsupported MODE/RELEASE, old numeric-pin requests and former RESET never invoke a callback. Verify exactly one invocation on each valid dispatched operation and correct propagation of provider errors and result ranges.
- Verify fixed-function reads and writes without MODE, optional mode initialization (including default output value), explicit cleanup, and normalized analogue/PWM limits. Use a debounced or otherwise processed input to verify that host polling does not control the provider's sampling schedule.
- Verify registration, begin/end, session replacement, disconnect and reconnect never dispatch resource callbacks, and that other resources and application services remain independent.
- Verify timeout and reconnect recovery without automatic mutation replay, explicit host mappings and no dependence on the physical board pin layout.
- Verify named method registration, discovery, read/write classification, dispatch with zero or multiple bounded arguments and return fields, reserved-key rejection, invalid arguments and application errors. An unregistered method, stale session, unsupported operation or discovery request must not invoke application code. Group 66 is omitted when no methods are registered.
- Exercise the Nano message-size and resource limits and the cooperative servicing budget; measure SRAM, including worst-case stack usage, with the target number of resource registrations.

## 12. Excluded from the initial profile

- The obsolete ASCII protocol, full MCUmgr firmware/OS/filesystem/shell functionality, and arbitrary remote memory or register access.
- Asynchronous notifications, subscriptions, interrupt configuration, built-in debouncing, built-in PWM generation or frequency configuration, and additional wire-level ADC resolutions. Application providers may use their own hardware or GPIOUtils to implement the registered operations.
- Built-in SPI, I2C and RF24 transaction services; these may be registered by applications separately.
- Concurrent outstanding requests, unbounded transfers and general runtime schema download.
- Wireless transports, authentication, encryption and application-level retransmission or exactly-once guarantees.

Local USB serial is the initial trust boundary. CRC detects corruption, not malicious alteration. No unauthenticated GPIO or application control interface shall be exposed to an untrusted network.
