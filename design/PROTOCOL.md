# PinBridge — Serial Protocol

**Status:** Draft, for review before implementation.

**Protocol version:** 1.0

This document specifies the wire interface between the PinBridge Arduino library and a host such as PyPinBridge. It implements the initial scope in [REQUIREMENTS.md](REQUIREMENTS.md). It does not specify either library's public programming interface.

## 1. Design principles

- Keep the Arduino implementation small enough for a classic ATmega328P Nano.
- Use a human-readable ASCII protocol that can be exercised with a serial terminal.
- Use native Arduino pin identifiers. The firmware does not know about Raspberry Pi BCM or BOARD numbering.
- Support a single outstanding request at a time.
- Acknowledge every accepted operation and report rejected operations explicitly.
- Bound all parsing and buffering. Validate a complete request before changing pin state.
- Keep hardware timing on the Nano. A serial round trip is not a real-time GPIO operation.

## 2. Serial transport and framing

| Parameter | Value |
|---|---|
| Baud rate | 115200 |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Flow control | None |
| Character encoding | ASCII |
| Line terminator | LF (`0x0A`) |
| Maximum line payload | 63 bytes, excluding an optional CR and the terminating LF |

Both endpoints shall emit LF-terminated lines and accept either LF or CRLF. A CR is valid only immediately preceding LF. The host shall not use CR alone as a line terminator.

A request is processed only when its complete line has been received. Receiving part of a command, including all its characters except the line terminator, shall not execute it.

Request tokens consist of uppercase ASCII letters, decimal digits and underscores. Spaces separate tokens; multiple consecutive ASCII spaces and leading or trailing ASCII spaces may be accepted. Commands and symbolic arguments are case-sensitive. Tabs, embedded CR, NUL and other characters outside the request alphabet are invalid.

A blank line (including one containing only spaces) is ignored. A line exceeding the maximum length shall be discarded through its terminating LF and shall produce exactly one `LINE_TOO_LONG` error. A malformed line shall not affect the parsing of subsequent lines.

The receive buffer can be fixed-size. There is no need for dynamically allocated strings, a general-purpose serialization format or an unbounded receive queue.

## 3. Requests, responses and transaction identifiers

### 3.1 Request

```text
<id> <command> [<argument> ...]
```

The transaction identifier is a decimal integer in the range 1–65535, written without a leading zero. It is allocated by the host and echoed by the controller. Identifier zero is reserved for framing errors that cannot reliably be associated with a request.

The controller does not maintain transaction history or deduplicate requests. An identifier identifies a response; it is not an exactly-once execution guarantee.

The host shall allow only one outstanding request. It shall not pipeline commands. The controller need not remember the preceding transaction identifier after responding.

### 3.2 Successful response

```text
<id> OK [<result> ...]
```

An operation without a return value produces only the identifier and `OK`. A value-returning operation includes its result as specified in the command reference.

### 3.3 Error response

```text
<id> ERR <error_code>
```

An error response carries the request identifier when it can be parsed reliably. Errors for oversized or invalid-character frames use identifier zero, regardless of their prefix. An invalid or missing identifier also produces an error with identifier zero.

No variable-length human-readable error descriptions are carried on the wire in version 1.0. A host library may translate error codes into diagnostic messages.

### 3.4 Example

In the examples in this document, the prefixes `H>` and `N>` indicate host-to-Nano and Nano-to-host traffic. They are not transmitted. Every displayed message is a separate line.

```text
H> 1 PING
N> 1 OK PONG
H> 2 VERSION
N> 2 OK 1.0
H> 3 MODE D2 OUTPUT 0
N> 3 OK
H> 4 WRITE D2 1
N> 4 OK
```

## 4. Startup, version and synchronization

### 4.1 Controller startup

After initializing its library state and serial interface, the controller shall transmit:

```text
READY 1.0
```

This unsolicited notification has no transaction identifier. It indicates that the controller has initialized its PinBridge state and is ready to accept requests. No ordinary GPIO output shall be driven by PinBridge before an explicit mode configuration.

Opening a classic Nano's USB serial port may reset the microcontroller. The host shall accommodate the bootloader and initialization delay. The host must also be able to connect when no reset occurs and the READY notification has already been sent.

While a connection is active, any new READY notification means the host shall invalidate cached pin modes and values, fail any outstanding request, and perform synchronization and a version check again. A READY notification is not a response to any command.

READY is the only unsolicited protocol message in version 1.0.

### 4.2 Synchronization handshake

The initial handshake uses PING with an optional host-generated cookie to distinguish a new reply from stale serial input. The cookie is exactly 16 uppercase hexadecimal digits, treated as an opaque string. A fresh, randomly chosen cookie is recommended for each synchronization attempt. No cryptographic authentication is implied.

The host shall:

1. Open and configure the serial port, allowing for any board reset and startup delay.
2. Ensure that it does not have another outstanding request.
3. Send the abort marker described below and discard startup text, stale responses and any error it produces while synchronizing.
4. Send a PING request with a fresh transaction identifier and cookie.
5. Wait for its matching identifier, `OK PONG` and exact cookie. Other lines do not complete synchronization.
6. Query VERSION and check the result before issuing any GPIO commands.

An abort marker is the two bytes `!` followed by LF. The exclamation mark is outside the valid request alphabet. Appending it to an incomplete request therefore invalidates that request rather than accidentally completing it. It does not undo an operation whose complete line has already been received. The error response to the abort marker is discarded during synchronization.

Example:

```text
N> READY 1.0
H> !
N> 0 ERR BAD_FRAME
H> 1 PING 0123456789ABCDEF
N> 1 OK PONG 0123456789ABCDEF
H> 2 VERSION
N> 2 OK 1.0
```

If an attempt fails, the host may retry synchronization with a new cookie and identifier; it shall not retry GPIO mutations as part of this process. If the controller reboots during synchronization, the host starts the handshake again.

The VERSION response is authoritative. A version 1.0 host shall accept version 1.0 and reject other versions unless it explicitly supports them. A future version may define backward-compatibility or capability-negotiation rules.

The handshake does not configure, release or restore GPIO outputs on an already running controller.

## 5. Pin identifiers and capabilities

| Identifier(s) | Digital input/output | Analogue input | Hardware PWM |
|---|---|---|---|
| D0, D1 | Reserved for serial | No | No |
| D2, D4, D7, D8, D12, D13 | Yes | No | No |
| D3, D5, D6, D9, D10, D11 | Yes | No | Yes |
| A0, A1, A2, A3, A4, A5 | Yes | Yes | No |
| A6, A7 | No | Yes | No |

These are the canonical identifiers for a classic Nano. Bare numbers, D14–D19 aliases, physical header positions and Raspberry Pi GPIO numbers are not accepted on the wire.

The table describes the standard Nano hardware, not every integrated or application-specific board. Firmware may reserve additional pins for application peripherals; requests for those pins shall be rejected. How the Arduino application specifies such reservations is an Arduino API design matter, not a serial command.

D0 and D1 shall always be reserved. MODE, WRITE, READ, ANALOG, PWM and RELEASE shall not change their state.

D10 is conventionally SPI SS, but it is not necessarily a particular peripheral's chip-select pin. The integrated Nano/nRF24L01 boards used by MorseR24 and Thermo55 have CE on D10 and CSN on D9; other variants may use D7 and D8. No RF24 or SPI transaction commands are defined in version 1.0.

## 6. Pin state

PinBridge shall track which digital pins it controls and the configured mode of each such pin.

- A pin is initially unclaimed by PinBridge. Its electrical state may be determined by the microcontroller or the surrounding sketch.
- MODE claims and configures an available digital pin. Reconfiguring a claimed pin replaces its previous mode.
- READ, WRITE and PWM require a suitable explicit configuration. They do not implicitly claim or change a pin's direction.
- ANALOG on A0–A5 requires an explicit input configuration. A6 and A7 are analogue-only, so they do not require MODE.
- RELEASE returns a claimed pin to input mode with its internal pull-up disabled and relinquishes it.
- RESET releases all pins controlled by PinBridge, not all microcontroller pins.

The controller shall validate the full set of arguments, pin capabilities, reservations and current configuration before performing a requested change.

The application shall not manipulate a pin concurrently with PinBridge unless the pin has been released. A reservation mechanism may be used to prevent the library from claiming pins required by the surrounding sketch.

## 7. Command reference

In syntax descriptions below, angled brackets denote required arguments and square brackets denote optional arguments; the punctuation is not transmitted. All numeric arguments are unsigned decimal integers. A value containing non-decimal characters, a sign, or an out-of-range number is invalid. Leading zeros in ordinary numeric arguments are allowed; transaction identifiers are canonical as specified in Section 3.

### 7.1 PING

```text
<id> PING [<cookie>]
```

Verify that the controller is responding. PING without a cookie returns PONG. With a valid synchronization cookie, it returns PONG followed by that exact cookie.

```text
H> 10 PING
N> 10 OK PONG
H> 11 PING 0123456789ABCDEF
N> 11 OK PONG 0123456789ABCDEF
```

PING does not affect pin state.

### 7.2 VERSION

```text
<id> VERSION
```

Return the serial protocol version, not necessarily the Arduino library's release version.

```text
H> 12 VERSION
N> 12 OK 1.0
```

### 7.3 MODE

```text
<id> MODE <pin> INPUT
<id> MODE <pin> INPUT_PULLUP
<id> MODE <pin> OUTPUT [<initial_value>]
```

Configure a digital-capable pin.

| Mode | Meaning |
|---|---|
| INPUT | High-impedance input, internal pull-up disabled. |
| INPUT_PULLUP | Input with internal pull-up enabled. |
| OUTPUT | Digital output with an explicit initial value; defaults to 0. |

The optional initial value is allowed only for OUTPUT and must be 0 or 1. The controller shall prepare the requested initial output level before enabling output drive where supported by the hardware, minimizing avoidable transitions. Absolute glitch-free operation is not guaranteed, particularly when replacing a previous pin mode.

MODE replaces any previous mode and stops any PWM previously generated by PinBridge on that pin. Repeated MODE OUTPUT without an initial value sets the output low again.

```text
H> 20 MODE D2 OUTPUT 0
N> 20 OK
H> 21 MODE D4 INPUT_PULLUP
N> 21 OK
H> 22 MODE A0 INPUT
N> 22 OK
```

There is no INPUT_PULLDOWN mode on the standard Nano. An external pull-down may be used with INPUT.

### 7.4 READ

```text
<id> READ <pin>
```

Read an explicitly configured digital pin. The pin may be an input, an input with internal pull-up, or a digital output not currently generating PWM. Return the sampled digital level as 0 or 1, not a cached copy of the last WRITE command.

```text
H> 30 READ D4
N> 30 OK 1
```

READ on a pin currently generating PWM returns WRONG_MODE rather than interfering with the PWM signal.

### 7.5 WRITE

```text
<id> WRITE <pin> <value>
```

Set a pin already configured as OUTPUT to a digital level. The value shall be 0 or 1.

WRITE cancels any PWM generated by PinBridge on that pin and leaves it as an ordinary digital output. WRITE on an input pin is rejected; it shall not silently change the pull-up resistor or pin direction.

```text
H> 40 WRITE D2 1
N> 40 OK
H> 41 WRITE D2 0
N> 41 OK
```

### 7.6 ANALOG

```text
<id> ANALOG <pin>
```

Sample A0–A7 using the standard Nano's ADC configuration and return a raw unsigned 10-bit ADC count in the range 0–1023. No voltage conversion, averaging, calibration or reference-voltage adjustment is performed by this command.

A0–A5 shall first be configured as INPUT or INPUT_PULLUP. An enabled pull-up can influence the measured voltage. A6 and A7 may be sampled without a preceding MODE command. Sampling a digital output is rejected.

```text
H> 50 MODE A0 INPUT
N> 50 OK
H> 51 ANALOG A0
N> 51 OK 723
H> 52 ANALOG A6
N> 52 OK 512
```

### 7.7 PWM

```text
<id> PWM <pin> <duty>
```

Set hardware PWM duty cycle on a PWM-capable pin already configured as OUTPUT. The duty argument is an unsigned 8-bit value in the range 0–255.

| Duty | Behaviour |
|---:|---|
| 0 | Constant low; PWM inactive. |
| 1–254 | Hardware PWM at the board's standard frequency for that pin. |
| 255 | Constant high; PWM inactive. |

The exact frequency and resolution depend on the hardware and timer configuration. The command does not accept a frequency argument and shall not reconfigure timer prescalers, waveform modes or other timing parameters merely to satisfy an arbitrary frequency request.

```text
H> 60 MODE D9 OUTPUT 0
N> 60 OK
H> 61 PWM D9 128
N> 61 OK
H> 62 WRITE D9 0
N> 62 OK
```

Hardware PWM continues without additional host commands until changed, released, or interrupted by a controller reset or power loss. A non-PWM-capable pin shall return UNSUPPORTED; the firmware shall not substitute a digital high or low based on the duty value.

### 7.8 RELEASE

```text
<id> RELEASE <pin>
```

Release one available digital pin. If claimed, stop its PWM, disable output drive and the internal pull-up, and relinquish ownership. An already unclaimed available digital pin returns OK without changing its hardware state.

This command permits per-pin cleanup without resetting unrelated pins. It is not applicable to A6 or A7, since their analogue-only reads do not create a persistent GPIO mode.

```text
H> 70 RELEASE D2
N> 70 OK
```

### 7.9 RESET

```text
<id> RESET
```

Release every digital pin currently controlled by PinBridge as if RELEASE were issued for each of them. Do not change reserved or unclaimed pins.

RESET is a logical GPIO reset, not a microcontroller restart. It returns OK after completing the operation and does not emit READY. The host shall clear its cached pin configuration when RESET succeeds.

```text
H> 80 RESET
N> 80 OK
```

An input state is not guaranteed to be safe for every attached circuit. External hardware must be designed to tolerate startup, release, reset and power loss.

## 8. Error codes

The following codes are the defined version 1.0 error vocabulary.

| Code | Meaning |
|---|---|
| BAD_FRAME | Invalid character or misplaced CR in the request. |
| LINE_TOO_LONG | Line exceeds the maximum payload length. |
| BAD_ID | Missing, invalid or out-of-range transaction identifier. |
| UNKNOWN_COMMAND | Unrecognized or missing command token. |
| BAD_ARG_COUNT | Too few or too many arguments for the command or selected mode. |
| BAD_PIN | Unrecognized canonical pin identifier or nonexistent pin. |
| RESERVED_PIN | Pin is reserved for serial communication or an application-specific peripheral. |
| UNSUPPORTED | Requested operation is not supported by the pin's hardware capabilities. |
| BAD_MODE | Unrecognized MODE mode argument. |
| BAD_VALUE | Invalid numeric value, out-of-range value or malformed PING cookie. |
| NOT_CONFIGURED | Operation requires a pin already configured by MODE. |
| WRONG_MODE | Pin is configured, but its current mode is unsuitable for the operation. |

For consistent behaviour, validation proceeds through framing, identifier, command, argument structure, pin validity and reservation, command argument validity, pin capability, then configuration/state, in that order. Do not apply a pin-capability or state check to commands that do not operate on a pin. Only one error is returned for a rejected request.

Examples:

```text
H> 90 MODE D0 OUTPUT
N> 90 ERR RESERVED_PIN
H> 91 MODE D99 INPUT
N> 91 ERR BAD_PIN
H> 92 MODE A6 OUTPUT
N> 92 ERR UNSUPPORTED
H> 93 WRITE D2 2
N> 93 ERR BAD_VALUE
H> 94 MODE D4 INPUT
N> 94 OK
H> 95 WRITE D4 1
N> 95 ERR WRONG_MODE
H> 96 PWM D4 128
N> 96 ERR UNSUPPORTED
H> 97 READ
N> 97 ERR BAD_ARG_COUNT
H> 98 UNKNOWN
N> 98 ERR UNKNOWN_COMMAND
H> hello
N> 0 ERR BAD_FRAME
H> 0 PING
N> 0 ERR BAD_ID
```

An error shall leave the existing pin configuration and output state unchanged. The transport itself may fail or the microcontroller may reset independently of request validation.

## 9. Timeouts, communication failures and recovery

The firmware's receive processing shall not wait indefinitely for more characters in an incomplete line. It may retain a bounded partial line until a terminator or an abort marker is received. It shall not execute that partial line merely because time has elapsed.

The host shall use configurable timeouts. Suggested initial host defaults are 500 ms for an ordinary command response and an overall 5 s startup synchronization deadline; these are proposed implementation defaults, not mandatory wire-level timings.

If a command times out or communication is interrupted:

- The host shall report failure; a missing acknowledgement does not prove the command did not execute.
- The host shall treat cached pin state as unknown rather than assuming the operation succeeded or failed.
- Do not issue another ordinary command into an unsynchronized stream.
- Do not automatically replay a GPIO mutation or reapply output state.
- Reestablish synchronization using the abort marker and fresh PING cookie, then check VERSION. Replies with an unexpected identifier or cookie shall not complete the pending request.
- A successful synchronization alone does not establish pin configuration. The application must explicitly choose whether to issue RESET and reconfigure pins, or otherwise recover its intended state.

Transaction identifiers may wrap from 65535 to 1 after requests have completed. The host shall not reuse an identifier for an unresolved request; recovery uses a new identifier and fresh cookie.

An unexpected READY or malformed response during normal operation invalidates the outstanding transaction and requires resynchronization. Error responses with identifier zero during ordinary operation are treated as framing failures, not acknowledgements of a pending command.

Version 1.0 does not require a heartbeat or controller-side communication-loss watchdog. In the absence of a reset or power loss, configured pin states may persist after loss of serial communication. A serial reopen may itself reset the Nano. A configurable output fail-safe policy is a separate design extension.

## 10. Illustrative application session

Configure one output and one input, read the input and an analogue channel, then release the output and reset the remaining controlled pins:

```text
H> 101 MODE D2 OUTPUT 0
N> 101 OK
H> 102 MODE D4 INPUT_PULLUP
N> 102 OK
H> 103 WRITE D2 1
N> 103 OK
H> 104 READ D4
N> 104 OK 0
H> 105 ANALOG A7
N> 105 OK 468
H> 106 RELEASE D2
N> 106 OK
H> 107 RESET
N> 107 OK
```

With the proposed default host mapping in REQUIREMENTS.md, a PyPinBridge application using BCM GPIO 17 would translate that pin to D2. The host alone performs this mapping.

## 11. Protocol conformance tests

The implementation should eventually be exercised with at least the following cases, in addition to normal command examples:

- Startup with and without an Arduino reset; version mismatch; stale replies with incorrect identifiers or cookies.
- LF and CRLF input, split serial reads, multiple complete requests supplied sequentially, and an incomplete request that has no hardware effect.
- Aborting a partial mutation before its terminator, then synchronizing without applying the mutation.
- Oversized lines; illegal characters; invalid identifiers; missing, extra and invalid arguments; parser recovery.
- All pin types, digital modes, input pull-up, ADC limits, PWM limits and unsupported operations.
- Rejected commands leaving an existing output unchanged.
- Releasing one pin without disturbing others; RESET not touching reserved or unclaimed pins.
- Initial output value, reconfiguration of an active PWM pin, and READ not disturbing PWM.
- Timeout after a potentially executed mutation, unexpected reset, and disconnection without automatic mutation replay.

## 12. Excluded from protocol version 1.0

- Asynchronous GPIO edge and sensor notifications.
- Debounce, interrupt configuration, timed pulses and arbitrary PWM frequencies.
- SPI, I2C and RF24 transactions.
- Multiple simultaneous outstanding requests or binary/bulk transfers.
- Authentication, encryption, checksums and application-level retransmission guarantees.

The protocol is intended for a locally attached USB serial controller under the host's control. It is not an authenticated or safety-critical control protocol.
