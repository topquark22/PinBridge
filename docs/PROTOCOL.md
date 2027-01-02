# Wire protocol reference

[Documentation index](README.md)

This is the implemented PinBridge 1.2.1 wire profile for host
implementations. It uses [SMP v2](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html)
and [CBOR](https://www.rfc-editor.org/rfc/rfc8949.html), not a separate
ASCII command language. The longer [design specification](../design/PROTOCOL.md)
provides rationale and CDDL. See [Versioning and compatibility](COMPATIBILITY.md)
for the independent library, protocol and application versions.

The maps below use CBOR diagnostic notation; they are not JSON text
sent to the Arduino. R and W in tables mean SMP READ and WRITE
requests, respectively.

## Serial framing

- 115200 baud, 8N1, no flow control.
- At most 128 decoded bytes per SMP message (header plus payload).
- At most one outstanding request on the connection.
- SMP serial/console framing, with 2-byte markers, Base64 and LF.

The raw data before Base64 encoding is the concatenation of a 2-byte
big-endian length, the complete SMP message, and a 2-byte big-endian
CRC. The length is the size of the SMP message plus two CRC bytes; it
does not include the length prefix itself. CRC-16/XMODEM uses
polynomial 0x1021, initial value 0, no reflection or final XOR; it
covers the SMP message only. The ASCII string 123456789 has CRC
0x31c3.

Split the raw stream into fragments, Base64-encoding each fragment
independently with standard canonical padding. Prefix the first
fragment with bytes 06 09 (hex) and continuation fragments with 04 14
(hex); append LF (0A hex) to each fragment. There are at most 124
Base64 characters per frame, corresponding to at most 93 raw bytes.
Including marker and LF, a frame is at most 127 wire bytes. Keep the
length in the first fragment and both CRC bytes together in the
final fragment, as emitted by PinBridge's transmitter. Do not add
CR, spaces or arbitrary debug text to the stream.

The maximum decoded length including prefix and CRC is 132 bytes.
PinBridge incrementally decodes fragments and enforces bounds and
padding before dispatch. An incomplete assembly expires after
1000 ms from the first start marker (not from the last byte).
Invalid Base64, inconsistent lengths, invalid CRC, or an incomplete
frame are discarded without executing a callback. A subsequent valid
start marker can resynchronize framing.

## SMP envelope

The eight-byte request header:

| Byte offset | Field |
|---:|---|
| 0 | Bits 7–5 reserved (zero); bits 4–3 version (1 for SMP v2); bits 2–0 operation |
| 1 | Flags (zero) |
| 2–3 | CBOR payload size in bytes, unsigned big-endian |
| 4–5 | Group ID, unsigned big-endian |
| 6 | Sequence number, unsigned byte |
| 7 | Command ID, unsigned byte |

Read request operation 0 uses first byte 0x08; its response operation
1 uses 0x09. Write request operation 2 uses 0x0A and its response
operation 3 uses 0x0B. Response group, command and sequence match
the request. Verify the response version, flags, operation, group,
command, sequence and exact length. Sequence numbers are eight bits
and wrap; they do not deduplicate requests.

An invalid envelope may be discarded without a reply. A structurally
valid request with encoded version 0 or greater than 1 receives the
appropriate version error. A payload is exactly one CBOR map, with
at most 120 bytes. Use an empty map for an argument-free standard
command, not an absent payload.

## Group catalogue

| Group ID | Contract | Availability |
|---:|---|---|
| 0 | Standard OS management (subset) | Always |
| 10 | Standard enumeration (subset) | Always |
| 64 | org.pinbridge.gpio 2.0 | If resources registered |
| 65 | org.pinbridge.metadata 2.0 | Always |
| 66 | org.pinbridge.methods 1.0 | If methods registered |
| 67–255 | Reserved | Not exposed |
| 256–65535 | Sketch-defined service | Explicit registration only |

Enumeration order is 0, 10, 64 if present, 65, 66 if present, then
custom groups in registration order. This order is stable while a
server is active. No individual resource or command is automatically
added because of the Arduino board or connected peripherals.

## Standard SMP commands

These commands do not require a session token.

| Group | ID | Op | Request | Successful response |
|---:|---:|---|---|---|
| 0 | 0 | R/W | `{"d":"hello"}` | `{"r":"hello"}` |
| 0 | 6 | R | `{}` | `{"buf_size":128,"buf_count":1}` |
| 10 | 0 | R | `{}` | `{"count":3}` (example) |
| 10 | 1 | R | `{}` | `{"groups":[0,10,65]}` (example) |
| 10 | 2 | R | `{"index":0}` or `{}` for index 0 | `{"group":0}` |

The group-by-index result includes `"end":true` only for the last
index. An out-of-range index gives standard not-found error 5.
Index is an unsigned integer within 0–65535. Group details command
10/3 is not implemented. There is no standard reset, firmware update,
shell, filesystem or raw-memory command in this profile.

## Metadata (group 65)

All metadata commands are session-independent.

| ID | Op | Request | Successful response |
|---:|---|---|---|
| 0 | R | `{}` | `{"arch":"AVR","lib":"1.2.1"}` |
| 1 | R | `{}` | `{"app":"PinBridge","appver":"1.2.1"}` (default) |
| 2 | R | `{"group":64}` | `{"name":"org.pinbridge.gpio","major":2,"minor":0}` |
| 3 | W | `{"sid":h'0123456789ABCDEF'}` | `{"sid":h'0123456789ABCDEF'}` |

Command 2 queries a registered private group (including 65 itself).
An absent private group or a standard group has no such contract and
returns error 5. Service version components are unsigned 16-bit
integers. Architecture is informational, not a hardware pin profile;
current code recognizes AVR, SAMD, ESP8266, ESP32, SILABS and unknown,
but only the classic Nano is the initial hardware target.
The `lib` field is informational; host and firmware release versions
need not match. Explicit sketch identities are independent of `lib`;
the default application version follows the library version.

The example sid is a CBOR byte string of eight bytes, not a hexadecimal
text string. Command 3 replaces the active session with the supplied
token without calling any resource or application callback.

## Synchronize a connection

A compatible host normally performs the following:

1. Open the actual serial port and allow any bootloader/reset delay.
   Discard stale input; permit partial-frame timeout if needed.
2. Send OS echo with a fresh host-generated 16-hex-digit text string.
   Verify the exact echo and matching response envelope.
3. Read parameters and enumerate groups. Query metadata group 65's own
   identity/version, then discover device/application information and
   relevant service contract identities. Reject incompatible versions.
4. Generate a fresh independent eight-byte token, establish the session
   with metadata command 3 and verify the echoed byte string.
5. Discover registered resources and methods as required. Validate
   the application identity/version and requested capabilities before
   making calls.

All requests to GPIO, named methods and custom application groups
(including discovery) require the same current sid, and all their
successful responses echo it. A missing, incorrectly typed, wrong-size
or stale token in an otherwise dispatchable stateful request produces
group 65 error 1 (NO_SESSION). No resource or application handler runs
in that case. Errors do not echo sid; ordinary standard and metadata
results do not have a session field except establishment itself.

The token is a logical reset/stale-session check, not a secret,
authentication, authorization or replay prevention. Any peer that
can access the serial channel can establish a new session. A reset,
end() or begin() clears the stored token. There is no built-in
heartbeat or disconnect watchdog.

## Named GPIO service (group 64, v2.0)

All request and successful result maps in this table additionally
include the eight-byte sid field. Resource identity is the text name,
not the index returned during enumeration.

| ID | Name | Op | Additional request fields | Additional success fields |
|---:|---|---|---|---|
| 0 | RESOURCE_COUNT | R | none | count |
| 1 | RESOURCE_INFO | R | index (zero-based) | name, caps |
| 2 | MODE | W | name, mode, optional value | none |
| 3 | READ | R | name | value |
| 4 | WRITE | W | name, value | none |
| 5 | ANALOG | R | name | value |
| 6 | PWM | W | name, duty | none |
| 7 | RELEASE | W | name | none |

Mode, initial value, digital value, index and duty are unsigned CBOR
integers, not Booleans. Modes are 0=input, 1=input pull-up, 2=output.
An optional initial value is permitted only for mode 2 and is 0 or
1; if omitted the implementation passes false to the provider.
READ/WRITE levels are 0/1, ANALOG is normalized 0–1023, PWM duty
is 0–255. RESOURCE_INFO caps is an 8-bit mask (1=read, 2=write,
4=analog, 8=pwm, 16=input, 32=input pull-up, 64=output, 128=release).
An unknown name or index returns group 64 error 1. Fixed resources
need no MODE command. Command 7 releases only the specified resource;
there is no global reset.

For example, a digital write to the Minimal sketch:

```text
Group 64, command 4, WRITE
Request:  {"sid":h'0123456789ABCDEF',"name":"led","value":1}
Success:  {"sid":h'0123456789ABCDEF'}
```

## Named method service (group 66, v1.0)

All requests and successes include sid.

| ID | Name | Op | Additional request fields | Additional success fields |
|---:|---|---|---|---|
| 0 | METHOD_COUNT | R | none | count |
| 1 | METHOD_INFO | R | index (zero-based) | name, ops |
| 2 | CALL | R or W as declared | method, application arguments | application results |

The ops field is 1 for READ, 2 for WRITE. Only the declared operation
can invoke the method. Names follow the same 1–24-character syntax
as resource names. Unknown method names or indices return group 66
error 1. Argument and result semantics belong to the sketch. For example:

```text
Group 66, command 2, WRITE
Request:  {"sid":h'0123456789ABCDEF',"method":"setThreshold","value":42}
Success:  {"sid":h'0123456789ABCDEF'}
```

## Custom application services (groups 256–65535)

Metadata exposes each registered group's contract name and version.
The host chooses the group, command and operation specified by that
contract. Each request/result carries sid plus top-level scalar
application fields. A custom group's declared handler runs only if
the command, operation, CBOR map and session are valid. It is
responsible for validating the remaining application arguments.

## CBOR constraints

All request maps and successful application/method maps have at most
16 entries, including envelope fields. Keys are nonempty definite
text strings of up to 24 printable non-space ASCII bytes. Values
are integers, Booleans, definite valid UTF-8 text and definite
byte strings. A top-level map may use indefinite length. Duplicate
keys, trailing values, nested argument containers, tags, floats,
null and indefinite-length strings are rejected. Standard group
enumeration and grouped errors have their specified nested structures.

Requests may not contain rc or err. For custom application parameters
and results, sid, rc and err are reserved; for named methods, method
is reserved as well. Built-in command maps must have exactly the
documented fields (with optional fields as marked), while application
handlers validate their own argument schemas.

## Responses and failures

A standard SMP error is a map like `{"rc":3}`; a group-specific
error is a map like `{"err":{"group":64,"rc":3}}`.
A success response omits both error keys. A valid response may be
larger than the available buffer; in that case the server emits
an error instead of a truncated success. It cannot undo a side
effect already performed by an application handler.

See [Errors and recovery](ERRORS.md) for the implemented error codes
and reconnect procedure. Do not pipeline or automatically repeat
mutations. Client libraries may impose a smaller effective request
limit; for example, PyPinBridge reports 124 bytes with its initial
smpclient Auto mode despite the advertised 128-byte buffer.
