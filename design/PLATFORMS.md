# PinBridge — Board Profiles and Platform Portability

**Status:** Historical design draft. The planning budgets below are not measured values; later classic Nano builds and physical test results are recorded by release in [Validation](../docs/VALIDATION.md).

**Resource architecture revision:** The v2.0 contract in [PROTOCOL.md](PROTOCOL.md) and [ARDUINO_API.md](ARDUINO_API.md) eliminates the PinBridge board GPIO profile and platform GPIO backend. The physical pin tables and GPIO backend/ownership rules below describe the prior v1.0 design; they are not part of v2.0 discovery or dispatch. They may be useful as hardware reference material for sketch-defined providers. Transport portability and MCU resource budgets remain relevant.

[REQUIREMENTS.md](REQUIREMENTS.md), [PROTOCOL.md](PROTOCOL.md), [ARDUINO_API.md](ARDUINO_API.md) and [EXTENSIONS.md](EXTENSIONS.md) define the common SMP server and service architecture. This document specifies the target platform boundary, initial board profiles and portability acceptance criteria.

## 1. Target architectures

| Reference board | MCU / architecture | SRAM | Logic | Initial USB connection | Additional transport potential |
|---|---|---:|---|---|---|
| Classic Arduino Nano / Uno R3 | ATmega328P / 8-bit AVR | 2 KiB | 5 V | USB-to-UART bridge | External peripherals |
| Seeed Studio XIAO SAMD21 | SAMD21G18 / ARM Cortex-M0+ | 32 KiB | 3.3 V | Native USB CDC | External peripherals |
| Seeed Studio XIAO MG24 | EFR32MG24 / ARM Cortex-M33 | 256 KiB | 3.3 V | Onboard USB-to-UART interface | BLE / IP over Thread |
| LoLin NodeMCU V3 | ESP8266 / Xtensa LX106 | Core/application dependent | 3.3 V | USB-to-UART bridge | Wi-Fi / UDP |

The classic Nano remains the first bring-up target. Uno R3 is a separate profile of the same AVR architecture, not an identical pin layout. The other three architectural families are intended portability targets; support is not claimed until their actual Arduino core, board wiring, resource constraints and conformance tests have been verified.

The classic Nano's 32 KiB flash (part occupied by the bootloader) and 2 KiB SRAM define the initial minimal feature and buffer budget. Larger platforms may use different capacities, but do not need a different SMP envelope or GPIO interface.

## 2. Common server, board profile and platform backend

The common controller implements SMP v2, CBOR maps, the registration/dispatch table, session validation, pin ownership and the portable semantics of GPIO and application services. It shall not contain board-specific pin maps, AVR register arithmetic, assumptions about processor word size, or dependencies on a particular Arduino serial class.

Each board profile provides:

- A stable ASCII profile identifier and positive revision.
- A finite enumeration of logical wire pin IDs, human-readable labels, native Arduino identifiers and capability flags for the GPIO service.
- Exactly one logical ID and ownership record per physical pin, even when multiple native pin constants refer to it.
- Permanent reservations for unavailable hardware resources, transport pins and boot-critical or otherwise unsafe-to-expose resources.
- Board-specific default transport and the rules for translating native ADC/PWM results to portable protocol units.
- The applicable electrical limits, supported Arduino core and reference documentation.

A platform backend supplies verified hardware operations (digital modes and reads/writes, ADC, hardware PWM and release) and the board's default transport adapter. The common dispatcher and ownership system remain unchanged between backends. The backend must not silently assume shared timer/ADC configuration or substitute a different hardware operation. Commands unsupported by a particular pin or backend are rejected before mutation.

The selected Arduino board configuration selects the profile explicitly at compile time. Unsupported or ambiguous configurations fail clearly rather than falling back to AVR/Nano assumptions. The design shall permit additional profiles or backends to be supplied without modifying the SMP/CBOR protocol engine or unrelated services. No dynamic allocation or runtime loading of board definitions is required.

## 3. Logical IDs and capability discovery

Logical pin IDs are unsigned 16-bit values within a board profile; initial profiles deliberately use small consecutive IDs where convenient. Native Arduino numbers need not be equal to the logical IDs. Host mappings translate Pi BCM/BOARD pins to discovered logical IDs and verify profile ID/revision, labels and capabilities. Pi numbering is never sent to the firmware.

Every recognized pin has a descriptor with a label, capability mask and current reservation status as specified in PROTOCOL.md. Enumeration is by index; the returned logical ID, not that index, is used for GPIO commands. Omitted or unknown identifiers cannot be used. A known reserved pin remains unavailable even if its hardware capability bits are set. Application and selected-transport reservations are additional restrictions, never a way to expose a permanently reserved pin.

Static metadata can reside in flash (for example AVR PROGMEM using appropriate accessors). Results are generated one descriptor at a time, not as an unbounded RAM array or CBOR document. Profile revisions change when wire identifiers, baseline capabilities or permanent reservations change. Local sketch reservations may change at runtime without a revision; every operation remains subject to firmware validation.

The profiles below define proposed initial logical layouts. Hardware PWM/pull-up/ADC capability flags must be checked with the selected board core and verified on actual hardware; this design is not a claim of completed validation.

### 3.1 Classic Arduino Nano (AVR_NANO, revision 1)

| Logical IDs | Labels | Digital input/output | Analogue input | Hardware PWM |
|---|---|---|---|---|
| 0–1 | D0–D1 | Reserved for default USB serial | No | No |
| 2, 4, 7, 8, 12, 13 | Corresponding D-label | Yes | No | No |
| 3, 5, 6, 9, 10, 11 | Corresponding D-label | Yes | No | Yes |
| 14–19 | A0–A5 | Yes | Yes | No |
| 20–21 | A6–A7 | No | Yes | No |

Digital-capable, nonreserved pins support INPUT_PULLUP. A6/A7 are analogue-only and cannot acquire digital claims. D14–D19 native aliases refer to the same underlying A0–A5 pins; do not expose duplicate logical IDs. D0/D1 are permanently reserved in this profile. Default connection uses Arduino HardwareSerial Serial, 115200 baud, 8N1.

The proposed host default BCM/BOARD mapping remains in REQUIREMENTS.md. Physically wired peripherals (such as integrated nRF24L01 boards) may reserve additional pins; their profile must identify the wiring before remote access is enabled.

### 3.2 Classic Arduino Uno R3 (AVR_UNO, revision 1)

The Uno uses the same proposed logical IDs 0–19 and capabilities as the Nano for D0–D13 and A0–A5. A6/A7 are absent from the Uno R3 header and logical IDs 20–21 are not valid. Its own host mapping shall be selected or configured, even where the mapping coincides with the Nano. Nano-specific analogue-only requests shall not be silently redirected.

### 3.3 XIAO SAMD21 (XIAO_SAMD21, revision 1)

- Logical IDs 0–10 represent front/header pins D0–D10. Their analogue labels A0–A10 refer to the same physical pads; the D-label is the canonical descriptor label.
- All available digital-capable ADC pins require an input mode before ANALOG. D0/A0 also has a DAC function, but DAC is not PWM and is not exposed by GPIO v1.0. Verify the supported hardware PWM flags for each pad against the selected Arduino core; do not advertise DAC output as hardware PWM.
- The default connection is native USB CDC. D0/D1 are not reserved merely because the Nano uses those labels for its UART. If the sketch selects a physical UART or peripheral, reserve the actual pins it uses.
- Omit internal USB, SWD, reset, bootloader and power pins from ordinary GPIO descriptors. Do not assume the Plus variant has the same profile.
- GPIO is 3.3 V and not 5 V tolerant.

### 3.4 XIAO MG24 (XIAO_MG24, revision 1)

- Logical IDs 0–10 represent the front/header D0–D10 pins; A0–A10 are aliases to the same physical pads.
- Logical IDs 11–18 describe the additional D11–D18 pads as reserved in the initial profile until separately verified. D11/D12 are connected to the onboard SAMD11 USB interface and must remain reserved while it is used. D13–D18 are not enabled merely because the MCU advertises 19 GPIOs; access requires board/core verification and a revised profile.
- The default USB serial connection uses the onboard SAMD11 interface, not the MG24's own native USB peripheral. Verify the Arduino core's actual Serial binding and reserve its hardware resources.
- Exclude flash, RF-switch, battery measurement/control, debug and power signals that are not ordinary profile GPIO. The Sense variant includes additional onboard peripherals and requires its own verified profile or additional reservations.
- GPIO is 3.3 V. BLE/Thread are future transport possibilities, not part of the USB-serial milestone.

### 3.5 LoLin NodeMCU V3 (NODEMCU_V3, revision 1)

Labels and native ESP8266 GPIO numbers differ. Proposed logical IDs are based on the printed header labels, not the native GPIO values.

| Logical ID | Label | Native ESP8266 GPIO | Default policy |
|---:|---|---:|---|
| 0 | D0 | 16 | Digital; ordinary internal pull-up not exposed |
| 1 | D1 | 5 | Digital |
| 2 | D2 | 4 | Digital |
| 3 | D3 | 0 | Reserved (boot strap) |
| 4 | D4 | 2 | Reserved (boot strap / onboard LED) |
| 5 | D5 | 14 | Digital |
| 6 | D6 | 12 | Digital |
| 7 | D7 | 13 | Digital |
| 8 | D8 | 15 | Reserved (boot strap) |
| 9 | RX | 3 | Reserved (USB-connected UART) |
| 10 | TX | 1 | Reserved (USB-connected UART) |
| 11 | A0 | ADC input | Analogue-only |

Flash interface GPIO6–11 (header labels such as S0–S3, SC, SK) are not exposed as logical pins. The numbers shown above are logical IDs, not a direct mapping to those native flash GPIO numbers. Boot strapping pins shall not be unreserved at runtime in this initial conservative profile. Nonreserved ordinary digital pins expose pull-up support only where verified.

The ESP8266 Arduino core implements PWM in software; therefore GPIO v1.0, whose contract is hardware PWM only, reports no PWM capability and rejects PWM requests for every duty value. Core-managed software PWM may be designed as an explicit future capability, not an unnoticed substitution.

GPIO uses 3.3 V logic and is not 5 V tolerant. The A0 input voltage range depends on the actual board's ADC divider; confirm it before connecting a signal. The underlying ESP8266 ADC has a different absolute input limit from many NodeMCU boards' A0 header. The default connection is the USB-to-UART bridge, commonly CH340 on LoLin V3; confirm the exact board variant.

## 4. Portable operation rules

- Digital levels are 0 or 1. Digital direction and internal pull-up support are explicit capability flags. Input pull-down is not an operation in GPIO v1, even if the hardware supports it.
- ADC results are normalized to the common unsigned 10-bit wire range 0–1023. Native Nano results need no conversion. On another board, use a known 10-bit setting or normalize a known native count to the wire range. Do not assume the native resolution or silently change unrelated application ADC/reference settings. Voltage conversion and electrical protection are not implicit.
- Hardware PWM duty arguments use the common unsigned 8-bit wire range 0–255. The backend maps to known native hardware settings without changing global prescalers or waveform modes merely to satisfy the service. No software PWM fallback.
- The backend must stop its PWM when a pin is reconfigured, written digitally or released, and minimize avoidable output transitions. Release returns the claimed pin to input with internal pulls disabled as far as the hardware allows. It does not undo external resistors, fixed boot circuitry or guarantee a safe external state.
- Initialization, RESET and shutdown never alter reserved or unclaimed pins. Every command is validated against the current reservations, capabilities and ownership before performing hardware mutations.
- Transport adapters shall support bounded nonblocking I/O and correct close/reopen/reset behavior; native USB and UART-backed Serial need not be subclasses of the same Arduino type.
- Use cooperative servicing; on ESP8266 allow the Arduino core sufficient time for background tasks. No platform-specific timing assumptions belong in the common dispatcher.
- GPIO service commands, pin descriptions and application contracts are independent of the transport; future BLE and UDP use their published SMP transport framing rather than the serial Base64 framing.

## 5. Nano feasibility and resource target

The full historical MCUmgr implementation targeted 32-bit MCUs and OS abstractions; a small SMP-compatible server and CBOR codec are proposed instead. No complete existing AVR SMP server has been verified. The following is a planning budget, not measured memory or a commitment to an exact private allocation:

| Component | Bytes |
|---|---:|
| Arduino core serial RX/TX rings | 128 |
| Other Arduino core state (estimate) | 64 |
| Decoded SMP receive buffer | 128 |
| Decoded SMP transmit buffer | 128 |
| Transport/framing/CRC/Base64 scratch | 32 |
| CBOR processing state | 48 |
| Service registry | 64 |
| GPIO ownership/configuration | 48 |
| Other controller/session state | 32 |
| Stack allowance | 384 |
| Total planned use | 1056 |
| Remaining for application globals/data | 992 |

The estimated additional static SRAM of PinBridge including GPIO is 480 bytes; the provisional acceptance target is at most 512 bytes. The stack allowance is separate, not a measurement or guarantee. Measure the application's total static RAM, stack and flash use with the intended bootloader and Arduino core. If needed, reduce configured message or registry capacities or reuse storage without weakening validation or changing wire semantics.

At 115200 baud with 8N1 a 64-byte UART receive ring fills in approximately 5.5 ms (the ring's effective capacity may be one byte less). The sketch must call update() sufficiently often; message processing and partial serial output shall be bounded and nonblocking.

Use incremental SMP framing and avoid retaining a full Base64 copy of a packet. CRC validation must complete before dispatch, even when fragments are received incrementally. Use fixed storage and bounded CBOR maps rather than a dynamically allocated object tree. The controller may advertise smaller capacities on a constrained board through the published SMP parameter command, and use indexed discovery when a complete table would exceed the packet budget.

### 5.1 Selected CBOR backend

[TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded), based on upstream TinyCBOR v7.1, is selected for the initial PinBridge implementation. The [Arduino port by TOKITA Hiroshi](https://github.com/soburi/tinycbor) is the starting point because it is already packaged for Arduino and includes explicit AVR-GCC adaptations. The [upstream TinyCBOR project](https://github.com/intel/tinycbor) is the reference for maintained code and fixes. Both the existing port and upstream TinyCBOR use the MIT license. Reuse the C encoder/parser with caller-owned fixed buffers and bounded contexts behind PinBridge's reader/writer interface; do not require the Arduino C++ singleton wrapper or expose TinyCBOR types to registered services. Use the same backend across the initial architectures where feasible.

The selection does not approve the existing port's unmodified `0.5.3-arduino2` revision for deployment. It predates [Intel security advisory INTEL-SA-01326](https://www.intel.com/content/www/us/en/security-center/advisory/intel-sa-01326.html) for uncontrolled recursion in versions before 0.6.1. Review relevant upstream changes and port or backport the necessary fixes while retaining AVR compatibility. The independently maintained TinyCBOR-Embedded Arduino package is integrated at version 1.0.0; the remaining qualification requirements below still apply.

Qualification shall include:

- Verify low-level C encoder/parser operation with the actual Arduino AVR toolchain. Measure flash, additional static SRAM and worst-case stack use rather than relying on source-derived context sizes or non-AVR measurements.
- Use allocation-free entry points; exclude heap-allocating string duplication and unnecessary JSON/pretty-printing helpers. Use explicitly sized buffers and check all error returns, integer types/ranges, string lengths and container completion.
- Enforce a small explicit nesting limit, including on any recursive validation or skip path. Reject malformed/truncated inputs, oversized declared lengths, duplicate or unknown keys as required by each contract, and trailing data before dispatch.
- Verify AVR's 16-bit `int` and `size_t` and its usual 32-bit `double`. Use the checked integer retrieval functions and never call binary64 APIs that assume an eight-byte native `double` on a target with a four-byte `double`; any floating-point service contract must use verified conversions or reject unsupported encodings.
- Validate interoperability against an independent SMP client and CBOR test vectors on each target. Preserve the protocol's CBOR/CDDL semantics independently of the backend.

Other CBOR libraries considered during design (not selected dependencies):

| Library | Reason to evaluate |
|---|---|
| [NanoCBOR](https://github.com/bergzand/NanoCBOR) | Targeted at constrained devices; reported small Cortex-M0+ decoder, AVR compatibility not measured here |
| [Minicbor](https://minicbor.readthedocs.io/en/latest/) | Incremental streaming without dynamic allocation |
| [zcbor](https://github.com/nordicsemi/zcbor) | Low-footprint schema-driven codec and CDDL validation/code generation |
| [libCBOR](https://github.com/ssilverman/libCBOR) | Arduino-oriented C++ library |

The alternatives remain available if TinyCBOR cannot meet the qualification requirements. Evaluate actual code size, static and stack RAM, malformed-CBOR bounds, 16-bit size_t/integer behavior on AVR, flash-resident metadata handling, supported data types, current maintenance and license before reconsidering the backend. Do not infer AVR performance from a Cortex benchmark.

## 6. Adding a platform

A new architecture or variant requires a verified board profile and the appropriate platform/transport adapter, not a new wire protocol or special cases in application services. Document the native mapping, pin availability and capabilities, logic and ADC limits, transport/reset behavior, reserved peripherals and resource budget. Give it a distinct profile identifier (or a revised compatible profile as defined by the metadata contract), update its host mapping as needed and validate its capabilities independently.

Required checks before claiming a supported profile:

- Build with its actual Arduino core and defined board selection; measure flash and RAM/stack use.
- Use an independent SMP client to exercise standard framing, echo, buffer parameters, discovery and private group calls.
- Verify every enumerated pin's native mapping, reserved status, input/output availability, pull-up, ADC/PWM capability and rejection behavior.
- Verify alias handling, hardware boot/flash/transport reservations, and application reservations.
- Verify initial output levels, MODE/WRITE/RELEASE/RESET, normalized values and PWM timer/resource conflicts.
- Verify startup and recovery, DTR/reset and native USB reconnect, stale session rejection and no unintended pin mutations.
- Verify a non-GPIO service can be registered, discovered and called without changes to common code.
- Verify sustained servicing, fragmentation, malformed/oversized frame handling and no unexpected allocation.

Expose only tested capabilities in a released profile. Unknown or unverified board variants shall not be silently treated as another supported board.

## 7. Hardware and core references

- [Arduino Nano](https://docs.arduino.cc/hardware/nano/)
- [Arduino Uno R3](https://docs.arduino.cc/hardware/uno-rev3/)
- [Arduino AVR HardwareSerial](https://github.com/arduino/ArduinoCore-avr/blob/master/cores/arduino/HardwareSerial.h)
- [Seeed Studio XIAO SAMD21 documentation](https://wiki.seeedstudio.com/Seeeduino-XIAO/)
- [Seeed Studio XIAO MG24 documentation](https://wiki.seeedstudio.com/xiao_mg24_getting_started/)
- [XIAO MG24 schematic](https://files.seeedstudio.com/wiki/XIAO_MG24/Getting_Start/XIAO_MG24_SCH.pdf)
- [ESP8266 Arduino core board definitions](https://esp8266-arduino.readthedocs.io/en/stable/boards.html)
- [ESP8266 Arduino core reference](https://arduino-esp8266.readthedocs.io/en/latest/reference.html)
- [Historical MCUmgr repository](https://github.com/apache/mynewt-mcumgr)

The planned profile and resource targets are subject to real-hardware validation; no implementation is part of this document.
