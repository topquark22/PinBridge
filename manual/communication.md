---
title: "Communication"
permalink: /manual/communication/
section: manual
---

A PinBridge connection is not an unstructured serial conversation. It is a synchronous request/response channel using SMP v2, CBOR and serial framing, plus logical application sessions. PyPinBridge implements this machinery for you; understanding it helps diagnose errors and design reliable sketch callbacks.

## Own the connection

Each host client manages one serial port, one discovered controller and one session. Use a single owner for a port. Native GPIO, Arduino-style calls, named methods, custom services and the RPi.GPIO facade can share that instance; opening a second serial connection to the same controller is not supported.

The simplest read-only inspection program uses a context manager:

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0") as bridge:
    print(bridge.device_info)
    print(bridge.application_info)
    print(bridge.capacity)
    for group, info in bridge.services().items():
        print(group, info)
```

Substitute your port. This deliberately does not invoke any application callbacks. The overview below uses Minimal as the reference, but discovery works with a management-only sketch as well. Confirm the expected application before performing any application operation whose semantics rely on a specific sketch.

For a long-running application, explicit lifecycle management is equivalent:

```python
from pypinbridge import PinBridge

bridge = PinBridge(port="/dev/ttyUSB0",
                   expected_app="Minimal", expected_appver="1.0.0")
try:
    bridge.connect()
    print(bridge.gpio.read("switch"))
finally:
    bridge.close()
```

`connect()` returns the same instance; calling it again while READY is idempotent. `close()` may be called when already closed. It does not request a release or output change. Opening or closing the actual serial port may nevertheless change modem-control lines and reset some boards.

## From byte stream to application operation

The standard transport is USB serial carrying 115200 baud, eight data bits, no parity, one stop bit and no flow control. Arduino's Serial Monitor is not a protocol client.

The communication path has four layers:

| Layer | Description |
|---|---|
| Ordered byte stream | USB serial and the controller's serial transport implementation |
| Serial framing | SMP serial transport marker, Base64-encoded length/message/CRC and line terminator; continuation frames for longer packets |
| SMP v2 envelope | Eight-byte header with operation, encoded version, flags, payload length, group ID, sequence and command ID |
| CBOR payload and service | Structured maps containing management fields, private service routing, session token and arguments/results |

The SMP wire profile uses a CRC-16 for accidental corruption detection, not cryptographic integrity. The encoded SMP version field is 1, representing protocol v2. Each request has a corresponding response with matching routing and sequence identifiers. PinBridge uses published management commands for echo, enumeration and packet buffer information, and its own private contracts for application operations.

For exact byte offsets, frame markers, CRC and continuation rules, consult the [wire protocol reference](https://github.com/topquark22/PinBridge/blob/main/docs/PROTOCOL.md); ordinary PyPinBridge users should not need to construct raw packets.

## Connecting and discovering

The client performs the following steps before exposing its READY interface.

1. **Open serial.** A board may reset when serial opens. PyPinBridge allows boot and startup delay.
2. **Synchronize.** Send SMP echo and verify the response; learn the controller's packet capacity.
3. **Enumerate services.** Discover the standard and private groups exposed on this particular sketch. Check the metadata contract name and major.
4. **Identify the device and sketch.** Read architecture, firmware library version, application name and version. Confirm any configured identity and validate appropriate service contracts.
5. **Establish a session.** Send a fresh eight-byte token using metadata command 3 and verify the echo of that token.
6. **Discover optional catalogues.** Read named GPIO resource capabilities and method operations as configured, validate any channel mapping, then enter READY.

Discovery does not invoke sketch callbacks. It reveals interface metadata, not physical hardware state, wiring, actual electrical mode, method signatures or custom command schemas.

### Connection states

| State | Meaning |
|---|---|
| CLOSED | No open client session |
| CONNECTING | Opening the serial link and synchronizing |
| DISCOVERING | Querying metadata, contracts and catalogues, establishing session |
| READY | Ordinary application calls permitted |
| NEEDS_RESYNC | Known communication/protocol fault; explicit recovery needed |

A connection failure during initial startup or discovery closes the client. A fault during an established transaction generally requires explicit recovery. Do not simply keep calling an interface that is in NEEDS_RESYNC.

## Service groups and contracts

A group is an SMP routing identifier, not a firmware library version.

| Group | Contract | Present when |
|---:|---|---|
| 0 | Standard OS management subset | Always |
| 10 | Standard enumeration subset | Always |
| 64 | org.pinbridge.gpio 2.0 | At least one registered resource |
| 65 | org.pinbridge.metadata 2.0 | Always |
| 66 | org.pinbridge.methods 1.0 | At least one registered method |
| 67–255 | Reserved for future PinBridge groups | Not exposed |
| 256–65535 | Custom service contract | Explicitly registered |

The client checks the built-in name and supported major independently of the firmware library release. A compatible higher minor is accepted, using only known semantics. Custom services may use different local group numbers on different sketches; their contract name and major/minor provide the versioned identity. See [Custom services]({{ '/manual/custom-services/' | relative_url }}) for resolving them.

The current GPIO/metadata v2 contracts cannot translate the earlier numeric-pin v1 contract. A successful serial echo alone does not establish application compatibility.

## Inspecting capabilities and packet capacity

These public discovery records are immutable. Session-bound properties require a READY client.

| Record | Useful fields |
|---|---|
| DeviceInfo | arch, lib |
| ApplicationInfo | app, appver |
| ServiceInfo | group, name, major, minor (private contract fields may be None for standard groups) |
| ResourceInfo | name, caps |
| MethodInfo | name, ops |
| PacketCapacity | buf_size, buf_count, request_limit, response_limit |

For a sketch known to offer both GPIO and methods, inspect its catalogues:

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0") as bridge:
    print(bridge.application_info)
    if 64 in bridge.services():
        for name, item in bridge.gpio.resources().items():
            print(name, item.caps)
    for name, item in bridge.methods().items():
        print(name, item.ops)
    print(bridge.capacity)
```

Absent GPIO is not an error for a methods-only sketch; an attempt to use unsupported GPIO is rejected. If methods are absent, `methods()` returns an empty mapping. `resources(refresh=True)` and `methods(refresh=True)` explicitly refresh the respective catalogues. A catalogue changing during the same session is a protocol fault. Optional discovery can be deferred (see [Configuration]({{ '/manual/configuration/' | relative_url }})).

## Session tokens and stale handles

The session identifier is an opaque eight-byte token sent with stateful private requests. The firmware verifies that it matches the active session before dispatching a handler; a successful stateful reply echoes it. A new session replaces the old token without calling the provider. Error replies omit the session field. Group 65 error 1 (NO_SESSION) means the token is absent, invalid or stale, regardless of the group to which the original request was addressed.

A session is **not** authentication, a login, encryption, authorization to physical hardware, or a unique device identity. Do not expose the serial connection to untrusted peers; anyone with sufficient transport access can potentially issue requests. Protect the host serial port physically and through appropriate OS permissions.

After close/reconnect, receive new GPIO, Arduino, RPC and custom service handles. The client tracks a local generation and rejects stale handles from older sessions. A facade's previous setup bindings must also be re-established. Reconnecting creates a new session, not a guaranteed board reset and not a restoration of previous application state.

## Payload bounds

On the reference Nano, the firmware has one 128-byte decoded message buffer for each direction. The SMP header is eight bytes, so the maximum CBOR payload is 120 bytes before accounting for keys, session and other routing fields. The pinned transport normally imposes a smaller effective request limit of 124 bytes including the header. Inspect actual capacities on the connected controller rather than assuming these figures apply to a different build.

For application commands, keep maps flat and small. Named methods allow at most 14 user argument fields; custom services at most 15. A successful response can have at most 15 application fields. Those are structural ceilings, not guarantees that a specific set of fields fits in the encoded packet. Use explicit contract-level pagination or chunking for larger data.

## Scheduling and response time

The firmware is cooperative. Its `update()` method consumes serial input and output within bounded per-call byte budgets and can complete at most one request per invocation. Sketch handlers execute synchronously inside it; they are not background tasks or scheduled interrupts.

Call `update()` regularly. Long delays, synchronous peripheral waits and indefinite loops in a callback can cause receive overruns, frame assembly timeouts or host timeouts. For ongoing work, return promptly, run it incrementally in the sketch's main loop, and expose a documented status or busy result. At 115200 baud, 64 wire bytes occupy about 5.6 ms; this gives an idea of why servicing the transport frequently matters, not a timing guarantee.

The client serializes ordinary transactions; multi-step Python sequences are not atomic transactions. Do not use host polling or serial timing as a substitute for deterministic local sampling, pulse generation or safety interlocks.

## Recovering from communication failure

If the serial link disconnects, a transaction times out, a response is invalid, or the firmware reports NO_SESSION, ordinary operations are blocked until recovery. A lost response does not establish whether the callback ran. Even a remote error may follow a side effect.

The correct procedure is to stop ordinary commands, decide whether reopening serial is appropriate, explicitly reconnect, rediscover and reconcile the physical/application state before performing another mutation. Use the application's available readbacks or a suitable independent measurement. Reacquire session-bound handles; never replay an uncertain write automatically.

The [Troubleshooting chapter]({{ '/manual/troubleshooting/' | relative_url }}) describes the error classes, step-by-step recovery and diagnostic workflow.

## Advanced: custom firmware transports

An application may supply a long-lived implementation of `PinBridgeTransport` to the explicit PinBridge constructor. The contract is:

- `begin(unsigned long baud)` starts the transport, `end()` stops it.
- `readByte()` returns 0–255 for an available byte or -1 without waiting.
- `writeByte(uint8_t byte)` reports true only if that byte was consumed. False indicates backpressure and the library may present the same byte again.
- Byte ordering is preserved, and all operations must be nonblocking.

Custom transport does not permit unframed messages, new speeds in the current firmware, simultaneous sessions or implicit network security. Use the [public transport/API reference](https://github.com/topquark22/PinBridge/blob/main/docs/API.md) and [Configuration]({{ '/manual/configuration/' | relative_url }}) if you need this advanced option. Most applications should use the standard Arduino Serial transport.

The next chapter applies this communication model to the sketch-defined [named GPIO resources]({{ '/manual/gpio/' | relative_url }}).
