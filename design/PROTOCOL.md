# PinBridge — SMP Protocol Profile

**Status:** Draft, for review before implementation.

**PinBridge interface release:** 1.0 (proposed)

This document specifies the wire interface between the PinBridge Arduino library and a host such as PyPinBridge. It replaces the earlier proposed ASCII serial protocol; no legacy compatibility is required because the earlier protocol was never implemented.

PinBridge adopts the [MCUmgr Simple Management Protocol (SMP)](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html), the [SMP transport specification](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_transport.html), [CBOR (RFC 8949)](https://www.rfc-editor.org/rfc/rfc8949.html) and [CDDL (RFC 8610)](https://www.rfc-editor.org/rfc/rfc8610.html). These specifications are authoritative for the envelope, standard commands, transport and data encoding. This document defines the supported subset and proposed PinBridge-specific services, not a new wire protocol.

## 1. Design principles

- Keep the implementation small enough for a classic ATmega328P Nano; no full MCUmgr stack, RTOS or dynamic allocation is required.
- Treat GPIO as one of several discoverable, independently versioned services.
- Keep the protocol independent of MCU architecture, native serial classes and Raspberry Pi BCM/BOARD numbering.
- Use standard SMP framing, transaction correlation and errors. Use bounded CBOR maps for PinBridge service requests and responses.
- Support one outstanding request at a time. Validate the complete message, command, parameters, session, capability and current state before performing a mutation.
- Keep hardware timing on the controller. A serial round trip is not a real-time GPIO operation.

## 2. Serial transport and framing

Version 1.0 uses the documented SMP UART/serial (console-framed) transport over USB, either through an external USB-to-UART bridge or native USB CDC.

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
| 64 | PinBridge GPIO service v1 |
| 65 | PinBridge device/profile/session and service metadata v1 |
| 66–255 | Reserved for future PinBridge-defined service contracts |
| 256–65535 | Application/library-defined groups (local allocation) |

Only registered groups are exposed. Groups 64 and above are the SMP application-specific range; these assignments are proposed PinBridge project conventions, not globally allocated SMP group IDs. A library's stable contract identity and interface version are distinct from its numeric group assigned on a device. The sketch must prevent collisions when it composes multiple libraries. See [EXTENSIONS.md](EXTENSIONS.md).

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
| 0 | read | `{}` | `{"profile":"AVR_NANO","rev":1,"arch":"AVR","lib":"1.0.0"}` |
| 1 | read | `{}` | `{"app":"PinBridge","appver":"1.0.0"}` |
| 2 | read | `{"group":64}` | `{"name":"org.pinbridge.gpio","major":1,"minor":0}` |
| 3 | write | `{"sid": h'0123456789ABCDEF'}` | `{"sid": h'0123456789ABCDEF'}` |

The group metadata command returns a stable private service contract name and independent interface version for the specified registered private group. Standard groups use the published SMP contracts; no private version identity is invented for them. Unknown groups produce an explicit error.

The profile identifier and revision identify a documented board pin layout and capability contract, not a unique physical device or authenticated identity. Profile IDs and revisions are defined in [PLATFORMS.md](PLATFORMS.md). A profile revision changes when its logical pin identifiers, baseline capabilities or permanent reservations change. Dynamic sketch reservations are reported separately. An unrecognized profile may still expose a compatible application service, but RPi.GPIO emulation requires a verified host mapping.

The `lib` version identifies the PinBridge library release. The application name/version are declared by the sketch. These are separate from the encoded SMP version and private service major/minor versions. A major-version mismatch shall be rejected unless explicitly supported. A host accepting a newer minor version shall use only its known compatible command and field semantics.

Illustrative CDDL for the metadata payloads:

```cddl
empty = {}
session-id = bstr .size 8
group-id = 0..65535
version-component = 0..65535
short-text = tstr .size (1..24)
service-name = tstr .size (1..40)

device-info = {
  "profile": short-text,
  "rev": 1..65535,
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

Contract names should use a project-controlled namespace (for example reverse DNS) and are stable across group assignments. The lengths above are UTF-8 byte limits; the profile and contract identifiers use ASCII. Payloads must fit the advertised packet capacity; none is an unbounded descriptor.

### 4.3 Session establishment and reset detection

SMP does not require a controller startup announcement. Do not send unsolicited ASCII READY messages.

The host shall:

1. Open and configure the serial connection, allowing for bootloader delay, DTR-induced reset or native USB reenumeration.
2. Discard stale input and incomplete framing state, and perform a standard echo with a fresh host-generated random 16-hex-digit string. Only an exact echo with matching SMP header fields completes this synchronization. On reconnect, wait out or reset any partial-fragment assembly as specified in Section 2.
3. Read communication parameters and enumerate supported groups. Query device/application and required service metadata and verify versions and mappings.
4. Establish a fresh host-generated eight-byte logical session token using group 65 command 3 (distinct from the echo string). Verify its echoed value.
5. Discover the GPIO pin descriptors, if the GPIO service is needed, and explicitly configure the desired pins. Application service discovery does not require a GPIO mapping.

The controller stores the current session token in RAM; no active token exists after startup or a reset. A successful session establishment replaces the previous token without claiming, releasing or restoring GPIO outputs or resetting application services. Only one logical host session is supported. All GPIO group requests and custom application group requests carry that token in their CBOR map as `sid`. A valid request with an absent or stale token is rejected without dispatching the operation (see Section 8). Successful private stateful replies echo `sid`; the host verifies it as well as the SMP header. Standard SMP management queries continue to use their published maps.

This is a reset/stale-session detection aid, not an authentication, authorization or replay-protection mechanism. In particular a peer able to send a session-establishment command can replace the token. The serial connection must be under the local host's control. Wireless transports require a separate security/session design.

The next stateful request after reset cannot execute until the host explicitly establishes a new session. The host may not detect a reset at the instant it occurs on UART-backed boards; it shall invalidate cached state on token failure, disconnection or a suspected reset. Recovery never implies that previously configured outputs remain active.

## 5. Pin identifiers and capabilities

Logical numeric identifiers are unsigned 16-bit values defined by the active board profile. They do not have to equal native Arduino numeric constants. Every physical pin has exactly one logical identifier even if the Arduino core provides multiple labels or aliases. [PLATFORMS.md](PLATFORMS.md) documents the initial profiles; there is no universal D0 assignment across boards.

The controller exposes recognized pins, including recognized reserved pins, through bounded individual pin descriptors. The host must not infer availability from the number of pins, their index, their label or another profile. A reserved pin is unavailable to every remote GPIO operation even if hardware capability bits are set. Reserved flash/boot or other internal resources may be omitted entirely if they are not legitimate GPIO identifiers for that profile.

### 5.1 GPIO discovery (group 64)

| ID | Operation | Request | Success response |
|---:|---|---|---|
| 0 | read | `{"sid":...}` | `{"sid":...,"count":22}` |
| 1 | read | `{"sid":...,"index":2}` | `{"sid":...,"pin":2,"label":"D2","caps":7,"reserved":false}` |

The first command returns the descriptor count, not the number of controllable pins. The second returns the descriptor at a zero-based enumeration index (not a logical pin ID). Out-of-range indices are errors. Enumeration order and logical ID assignment are stable for a profile revision; the reservation flag reflects the current state and can change if the sketch changes its reservations. The device validates current capability and reservation on every GPIO request.

Capability mask values for GPIO v1:

| Bit | Value | Meaning |
|---:|---:|---|
| 0 | 1 | Digital input |
| 1 | 2 | Digital output |
| 2 | 4 | Internal pull-up (INPUT_PULLUP) |
| 3 | 8 | Analogue input (normalized 10-bit result) |
| 4 | 16 | Hardware PWM output (8-bit duty argument) |

All other bits are reserved; a host must not interpret them as existing capabilities. Version 1 does not expose internal pull-down, interrupt configuration, DAC output, bus transactions or software PWM, even if the hardware supports those functions. Electrical voltage limits, timer sharing and actual ADC/PWM resolution are board-specific; the capability flag guarantees only the specified protocol operation.

The host's RPi.GPIO mapping translates BCM/BOARD numbers to discovered logical pin IDs. Firmware never interprets Pi numbering. A device with a smaller header may leave many Pi pins unmapped; do not substitute another pin.

## 6. Pin state

PinBridge shall track which digital pins it controls and the configured mode of each such pin.

- A pin is initially unclaimed by PinBridge. Its electrical state may be determined by the microcontroller or the surrounding sketch.
- MODE claims and configures an available digital pin. Reconfiguring a claimed pin replaces its previous mode.
- READ, WRITE and PWM require a suitable explicit configuration. They do not implicitly claim or change a pin's direction.
- ANALOG on a digital-capable ADC pin requires an explicit input configuration. An analogue-only pin (Nano A6/A7 or NodeMCU A0) does not require MODE.
- RELEASE returns a claimed pin to input mode with internal pulls disabled and relinquishes it.
- RESET releases all pins controlled by the GPIO service, not all microcontroller pins, application services or the session.

The controller shall validate the full set of arguments, pin capabilities, reservations and current configuration before performing a requested change.

The application shall not manipulate a pin concurrently with PinBridge unless the pin has been released. A reservation mechanism may be used to prevent the library from claiming pins required by the surrounding sketch.

## 7. GPIO command reference (group 64, interface v1.0)

The command names below are descriptive, not ASCII wire tokens. All operations are addressed using the SMP group/command ID and operation field. Each request includes `sid`; each successful reply includes the same `sid`. For readability, the following table omits that common field.

| ID | Name | SMP operation | Additional request fields | Additional success fields |
|---:|---|---|---|---|
| 0 | PIN_COUNT | read | none | `count` |
| 1 | PIN_INFO | read | `index` | `pin`, `label`, `caps`, `reserved` |
| 2 | MODE | write | `pin`, `mode`, optional `value` | none |
| 3 | READ | read | `pin` | `value` |
| 4 | WRITE | write | `pin`, `value` | none |
| 5 | ANALOG | read | `pin` | `value` |
| 6 | PWM | write | `pin`, `duty` | none |
| 7 | RELEASE | write | `pin` | none |
| 8 | RESET | write | none | none |

The field `mode` is a numeric enum: 0 = INPUT, 1 = INPUT_PULLUP, 2 = OUTPUT. Digital values are integer 0 or 1, not arbitrary truthy values. No negative, floating-point or out-of-range numeric argument is accepted.

### 7.1 MODE

Configure an available digital-capable pin.

| Mode | Meaning |
|---|---|
| INPUT | High-impedance input, internal pulls disabled as far as hardware permits. |
| INPUT_PULLUP | Input with internal pull-up enabled. |
| OUTPUT | Digital output with an explicit initial value; defaults to 0. |

The optional initial value is allowed only for OUTPUT and must be 0 or 1. The controller shall prepare the requested initial output level before enabling output drive where supported by the hardware, minimizing avoidable transitions. Absolute glitch-free operation is not guaranteed, particularly when replacing a previous pin mode.

MODE replaces any previous mode and stops any PWM previously generated by PinBridge on that pin. Repeated MODE OUTPUT without an initial value sets the output low again. INPUT_PULLUP on an unsupported pin returns a group-specific unsupported error. There is no INPUT_PULLDOWN mode in version 1.0.

### 7.2 READ

Read an explicitly configured digital pin. The pin may be an input, an input with internal pull-up, or a digital output not currently generating PWM. Return the sampled digital level as 0 or 1, not a cached copy of the last WRITE command.

READ on a pin currently generating PWM returns WRONG_MODE rather than interfering with the PWM signal.

### 7.3 WRITE

Set a pin already configured as OUTPUT to a digital level. WRITE cancels any PWM generated by PinBridge on that pin and leaves it as an ordinary digital output. WRITE on an input pin is rejected; it shall not silently change the pull-up resistor or pin direction.

### 7.4 ANALOG

Sample an available ADC input and return an unsigned 10-bit count in the range 0–1023. On a classic Nano this is the raw ADC count. On other architectures use a known 10-bit ADC mode or normalize a known native full-scale count to 0–1023, rounding to nearest. Do not silently change shared ADC resolution or reference configuration or guess an unknown setting. No voltage conversion, averaging or calibration is performed by this command; input voltage limits and effective resolution remain board-specific.

Digital-capable ADC pins must first be configured as INPUT or INPUT_PULLUP. An enabled pull-up can influence the measured voltage. An analogue-only pin may be sampled without a preceding MODE command. Sampling a digital output is rejected.

### 7.5 PWM

Set hardware PWM duty cycle on a PWM-capable pin already configured as OUTPUT. The duty argument is an unsigned 8-bit value in the range 0–255.

| Duty | Behaviour |
|---:|---|
| 0 | Constant low; PWM inactive. |
| 1–254 | Hardware PWM at the board's standard frequency for that pin. |
| 255 | Constant high; PWM inactive. |

The exact frequency and native resolution depend on the hardware and timer configuration; the backend translates the 8-bit duty to the supported hardware range without silently changing global timer or resolution settings. The command does not accept a frequency argument and shall not reconfigure timer prescalers or waveform modes merely to satisfy an arbitrary frequency request.

Hardware PWM continues without additional host commands until changed, released, or interrupted by a controller reset or power loss. A non-hardware-PWM-capable pin returns UNSUPPORTED for every duty, including 0 and 255. Software PWM is not silently substituted; ESP8266 therefore rejects PWM in v1.0.

### 7.6 RELEASE

Release one available digital pin. If claimed, stop its PWM, disable output drive and internal pulls, and relinquish ownership. An already unclaimed available digital pin returns success without changing its hardware state.

This permits per-pin cleanup without resetting unrelated pins. It is not applicable to analogue-only pins since their reads do not create a persistent GPIO mode.

### 7.7 RESET

Release every digital pin currently controlled by the GPIO service as if RELEASE were issued for each of them. Do not change reserved or unclaimed pins, session state or application services.

RESET is a logical GPIO reset, not the standard SMP OS reset command or a microcontroller restart. The host shall clear its cached pin configuration when RESET succeeds. An input state is not guaranteed to be safe for every attached circuit. External hardware must tolerate startup, release, reset and power loss.

### 7.8 CDDL payload contracts

The following schema describes the proposed private GPIO maps. The command ID selects the appropriate request/response type; no schema text is sent on the wire. Metadata and errors are specified separately.

```cddl
pin-id = 0..65535
digital = 0..1
pin-index = 0..65535
gpio-count-response = {"sid": session-id, "count": 0..65535}
gpio-info-request = {"sid": session-id, "index": pin-index}
gpio-info-response = {
  "sid": session-id,
  "pin": pin-id,
  "label": tstr .size (1..16),
  "caps": 0..65535,
  "reserved": bool
}
gpio-mode-request = {
  "sid": session-id,
  "pin": pin-id,
  "mode": 0..2,
  ? "value": digital
}
gpio-pin-request = {"sid": session-id, "pin": pin-id}
gpio-write-request = {"sid": session-id, "pin": pin-id, "value": digital}
gpio-pwm-request = {"sid": session-id, "pin": pin-id, "duty": 0..255}
gpio-digital-response = {"sid": session-id, "value": digital}
gpio-analog-response = {"sid": session-id, "value": 0..1023}
gpio-empty-request = session
gpio-ack = session
```

Only MODE OUTPUT permits `value`; that conditional rule and reservation/ownership checks are additional semantic validation. PIN_COUNT and RESET use gpio-empty-request; READ, ANALOG and RELEASE use gpio-pin-request. MODE, WRITE, PWM, RELEASE and RESET use gpio-ack. GPIO pin discovery does not claim or configure pins.

## 8. Error codes

Use standard SMP v2 errors (see [management error definitions](https://docs.zephyrproject.org/latest/doxygen/html/group__mcumgr__mgmt__api.html)) for envelope/dispatcher failures, invalid CBOR or argument shape, unsupported group/command/operation, oversized replies, busy state and similar failures. Preserve their published numeric values and response format rather than inventing a second global error vocabulary.

Group-specific errors for the proposed GPIO contract (group 64):

| Code | Symbol | Meaning |
|---:|---|---|
| 1 | BAD_PIN | Unrecognized logical pin identifier or descriptor index. |
| 2 | RESERVED_PIN | Pin reserved by the profile, selected transport or application. |
| 3 | UNSUPPORTED | Operation or mode not supported by the pin's capabilities. |
| 4 | BAD_MODE | Invalid MODE enum. |
| 5 | BAD_VALUE | Invalid field value or combination. |
| 6 | NOT_CONFIGURED | Operation requires an explicit MODE configuration. |
| 7 | WRONG_MODE | Pin is configured, but its current mode is unsuitable. |

For a private stateful command with a missing or mismatched session token, return the group 65 error code 1 (NO_SESSION), including for a GPIO or application request. For an unknown private service queried through metadata, use standard MGMT_ERR_ENOENT. A group-specific SMP v2 error has the diagnostic form `{"err":{"group":64,"rc":2}}`; the host interprets the pair, not a global numeric code. SMP envelope errors use the standard top-level `rc`.

Validate transport and header, group/operation/command, CBOR shape and session, pin validity and reservation, argument values, capability and current configuration in that order. Return only one error. GPIO validation failures leave the existing pin configuration and output state unchanged. Application failures after valid dispatch may have side effects as documented by the service; lack of a response never proves an operation did not execute.

## 9. Timeouts, communication failures and recovery

Firmware receive and transmit processing shall be bounded and cooperative. A partial message cannot execute, and a stale partial frame shall not prevent recovery. Transmit backpressure and partial writes must not block the application loop.

The host uses configurable timeouts (suggested initial values: 500 ms ordinary request and 5 s startup deadline). On timeout, unexpected reply, reset suspicion or disconnection:

- Report failure and invalidate cached state; an absent acknowledgement does not prove the mutation failed.
- Do not send ordinary commands into an unsynchronized stream and do not automatically replay GPIO or application mutations.
- Reestablish framing/synchronization and repeat echo, parameters, metadata, service checks and fresh session establishment. Discard mismatched response headers or tokens.
- The application explicitly chooses whether to issue GPIO RESET and reconfigure its intended pins or otherwise recover its state.

Session establishment and discovery alone do not release or restore GPIO or reset application services. A successful logical GPIO RESET only releases claimed GPIO. A host must not assume a reconnect or an unsuccessful call implies a safe electrical state.

There is no mandatory heartbeat or communication-loss watchdog in v1.0. Pin states may persist after disconnection; reopening a serial port may independently reset the controller. A configurable output fail-safe policy is a separate design extension.

## 10. Illustrative application session

For the Nano profile, after standard discovery and session establishment with token h'0123456789ABCDEF', the following table illustrates SMP GPIO traffic. Request maps are CBOR diagnostic notation, not wire text. All responses have the matching sequence/group/command and response operation.

| Command | Request | Additional result |
|---|---|---|
| MODE (2/write) | `{"sid": h'0123456789ABCDEF', "pin":2,"mode":2,"value":0}` | none |
| WRITE (4/write) | `{"sid": h'0123456789ABCDEF', "pin":2,"value":1}` | none |
| MODE (2/write) | `{"sid": h'0123456789ABCDEF', "pin":4,"mode":1}` | none |
| READ (3/read) | `{"sid": h'0123456789ABCDEF', "pin":4}` | `"value":0` |
| ANALOG (5/read) | `{"sid": h'0123456789ABCDEF', "pin":21}` | `"value":468` |
| RELEASE (7/write) | `{"sid": h'0123456789ABCDEF', "pin":2}` | none |
| RESET (8/write) | `{"sid": h'0123456789ABCDEF'}` | none |

The response always includes the session token for successful GPIO commands. Pin 21 is A7 on the classic Nano profile. With the proposed default host mapping in REQUIREMENTS.md, BCM GPIO 17 translates to logical pin 2. The host alone performs this mapping.

## 11. Protocol conformance tests

- Interoperate with an independently implemented SMP client (for example [smpclient](https://pypi.org/project/smpclient/)): standard echo, parameters, enumeration, fragmented messages, SMP v2 errors and private groups.
- Compare encoded headers, CBOR maps and CRC/fragments against independent reference vectors; verify packet-size negotiation and exact maximum/minimum sizes.
- Startup with and without reset; native USB reenumeration; version/profile mismatch; stale replies and expired sessions.
- Split serial reads; multiple fragments; bad Base64, CRC, lengths, truncation, malformed CBOR, duplicate keys, excess nesting, unknown groups/commands, parser recovery and no hardware effect from an incomplete message.
- All pin types, modes, reservation rules, alias handling, normalized ADC and PWM limits on each target; ESP8266 software-PWM rejection.
- Rejected commands leaving existing output state unchanged; releasing one pin without disturbing others; GPIO RESET not touching reserved or unclaimed pins, session or services.
- Initial output value, reconfiguration of active PWM and READ not disturbing PWM.
- Timeout after potentially executed mutation, disconnect and unexpected reset without automatic mutation replay.
- Register and call a minimal custom service; verify discovery, version/identity checks, collisions, bounded response size and shared transaction serialization.
- Measure flash, static SRAM and worst-case stack usage on the classic Nano with a representative application, and test sustained cooperative servicing at 115200 baud.

## 12. Excluded from the initial profile

- The obsolete ASCII protocol, full MCUmgr firmware/OS/filesystem/shell functionality, and arbitrary remote memory or register access.
- Asynchronous notifications, subscriptions, interrupt configuration, debouncing, arbitrary PWM frequencies, software PWM and additional ADC resolutions.
- Built-in SPI, I2C and RF24 transaction services; these may be registered by applications separately.
- Concurrent outstanding requests, unbounded transfers and general runtime schema download.
- Wireless transports, authentication, encryption and application-level retransmission or exactly-once guarantees.

Local USB serial is the initial trust boundary. CRC detects corruption, not malicious alteration. No unauthenticated GPIO or application control interface shall be exposed to an untrusted network.
