# PinBridge — Requirements

**Status:** Draft, for review before implementation.

**Resource architecture revision:** The proposed v2.0 resource contract in [PROTOCOL.md](PROTOCOL.md) and [ARDUINO_API.md](ARDUINO_API.md) supersedes the physical-pin exposure, ownership/reservation, board-profile, default-mapping and GPIO-specific acceptance requirements below. Only explicitly registered, named resources and their callbacks are exposed; no direct GPIO access, automatic pin mapping or implicit cleanup is performed by PinBridge. The original pin-based requirements remain here as v1.0 design history, not requirements for v2.0.

## 1. Purpose and scope

PinBridge provides communication between a host and an Arduino-compatible embedded controller, exposing explicitly registered, discoverable application services. The first reference service is remote GPIO: a Raspberry Pi can use an external microcontroller without exposing the Pi's native GPIO header to experimental circuits, modifying its enclosure, or risking damage from an overvoltage on a native GPIO pin. The classic Arduino Nano is the first reference implementation.

The wire protocol shall be [MCUmgr Simple Management Protocol (SMP)](https://docs.zephyrproject.org/latest/services/device_mgmt/smp_protocol.html), with CBOR payloads and service schemas documented using CDDL. PinBridge implements a small SMP-compatible server rather than requiring the full MCUmgr library or an RTOS. GPIO is one service; the framework shall not assume that every request is a GPIO operation.

The project consists of two independent software components:

- **PinBridge:** a lightweight Arduino C++ library (this repository).
- **PyPinBridge:** a companion Python library for the Raspberry Pi (a separate repository).

The Arduino library shall be usable by hosts other than the Raspberry Pi. Raspberry Pi-specific numbering, mapping and application compatibility belong in the Python library.

## 2. Hardware and connection

- The first bring-up target is the classic ATmega328P-based Arduino Nano (16 MHz, 2 KB SRAM). The initial portability targets are classic Arduino Nano/Uno (AVR), Seeed Studio XIAO SAMD21 (ARM Cortex-M0+), Seeed Studio XIAO MG24 (ARM Cortex-M33), and LoLin NodeMCU V3 (ESP8266, Xtensa LX106). Each board has an explicit profile; see [PLATFORMS.md](PLATFORMS.md).
- Board support shall be extensible to additional Arduino cores, architectures and board variants without changing the common command parser, GPIO ownership rules or host API. A board profile specifies canonical pin identifiers, native pin mapping, capabilities and permanent reservations.
- The host is initially a Raspberry Pi 5, but the serial interface shall not depend on a particular Raspberry Pi model.
- The only required data connection between the Pi and the controller is USB serial (native USB CDC or a USB-to-UART bridge, depending on the board). No connection to the Pi's GPIO header is required or permitted by the architecture.
- The initial serial speed is 115200 baud.
- Transport pins and other hardware-reserved pins shall not be accessible as general-purpose pins. D0 and D1 are reserved on the classic Nano and Uno using their onboard USB-to-UART interface.
- D2–D13 and A0–A5 are available as digital GPIO on a standard Nano. A0–A7 support analogue input; A6 and A7 do not support digital GPIO.
- The classic Nano/Uno GPIO uses 5 V logic; both XIAO boards and the ESP8266 use 3.3 V logic and their GPIO must not be driven at 5 V. Voltage levels, ADC input ranges and other electrical limits depend on the board and are not normalized by PinBridge. Level shifting or appropriate protection may be required. USB does not provide galvanic isolation or protection from all electrical faults.

## 3. Arduino library

### 3.1 Design objectives

- The library shall remain small, reusable and independent of Raspberry Pi-specific concepts.
- It shall use native Arduino pin identifiers in its C++ API and board-profile logical numeric identifiers on the wire. Pins shall be discoverable with human-readable labels and capability descriptors; aliases for the same physical pin must not create separate ownership records.
- The common controller shall be independent of the board's Arduino serial class and the physical transport. The selected platform backend and transport adapter shall supply only the required board-specific functionality.
- It shall use bounded, fixed-size buffers and avoid dynamic allocation for framing, CBOR processing, service registration and dispatch. The provisional Nano goal is at most 512 bytes of additional static SRAM for the server and GPIO service, excluding Arduino core and stack; actual flash and worst-case stack usage shall be measured before claiming support.
- It shall not block the sketch's main loop while waiting for serial input.
- It shall validate pin identifiers, pin capabilities, modes and command arguments before changing hardware state.
- Reserved or invalid pins and unsupported operations shall result in explicit errors.
- The library shall not require application-specific peripheral drivers for the initial release. The service model shall support explicitly registered custom commands, with independent interface versions, from the outset. A built-in GPIO service may coexist with (or be omitted in favour of) application services.

A sketch should require little more than constructing a PinBridge instance, initializing it in `setup()`, and calling its update method from `loop()`. Exact class and method signatures will be decided during implementation design.

### 3.2 Initial functional requirements

| Operation | Purpose |
|---|---|
| SMP echo | Verify that the controller is responding. |
| SMP parameters / enumeration | Discover packet capacity and supported service groups. |
| Device / service metadata | Identify board profile, application and interface versions. |
| GPIO pin discovery | Enumerate logical pins, capabilities and current reservations. |
| MODE | Configure a digital input, input with internal pull-up, or output. |
| READ | Read a digital pin. |
| WRITE | Set a digital output high or low. |
| ANALOG | Read an available analogue input, using the protocol's common 10-bit result range. |
| PWM | Set hardware PWM duty cycle on a supported pin, where provided by the platform. |
| RELEASE | Release a claimed digital pin to input without an internal pull-up. |
| RESET | Restore pins controlled by PinBridge to their default input state without rebooting the microcontroller. |

GPIO operation names describe service semantics, not ASCII commands. SMP group/command IDs, CBOR payloads, argument ranges and errors are specified in [PROTOCOL.md](PROTOCOL.md).

The first release shall support hardware PWM duty cycle using the available hardware PWM outputs of each supported board. A platform without hardware PWM (including ESP8266) shall reject PWM requests explicitly; arbitrary frequencies and software PWM are not initial requirements. Each platform shall preserve the same command semantics and normalized numeric ranges.

### 3.3 Startup and reset behaviour

- On initialization, PinBridge shall not drive an output until it has been explicitly configured.
- Opening a serial connection may reset some boards (including a classic Nano); native USB boards may instead disconnect and reenumerate. The protocol shall allow the host to detect readiness and establish communication again after a reset or reconnect.
- A reset shall invalidate the host's cached pin state. The controller shall forget its logical session token on startup; custom stateful commands shall reject absent or stale sessions without changing GPIO or application state. The host shall not assume previous pin configuration remains active.
- A logical RESET command shall affect only pins controlled by PinBridge, not reserved serial or application-specific pins.
- The desired output state on loss of communication, and any optional watchdog mechanism, remain design decisions. No claim is made that an input or output state is universally safe for every external circuit.

## 4. Protocol

- Adopt SMP version 2 routing, framing and errors; use CBOR (RFC 8949) payloads and describe service-specific schemas using CDDL (RFC 8610). Use the documented SMP serial transport, including framing, fragmentation and CRC16; no proprietary ASCII or parallel legacy protocol is required.
- Support one outstanding request per connection initially. A complete validated request produces its matching SMP response or an explicit error; invalid or corrupted frames are discarded without unintended hardware changes. Do not automatically replay mutations after a timeout.
- Standard SMP echo, communication parameters and enumeration commands shall support initial synchronization and discovery. PinBridge-specific groups provide board/application metadata, session establishment and GPIO capabilities.
- The host shall discover the controller's active board profile, application, supported service identities/versions, available pins and capabilities. PinBridge's firmware remains authoritative for reservations and state validation. The host may use a configured profile-specific mapping, but shall confirm it against discovered identifiers and capabilities before enabling GPIO.
- Use bounded incrementally retrievable metadata so the classic Nano need not assemble an unbounded descriptor or service catalogue. Preserve portable interface and wire types independently of CPU architecture and native pin numbering.
- Version 1.0 uses local USB serial. Keep the protocol independent of the byte transport so standardized SMP BLE or UDP transports may be added later following a separate authentication, authorization and session design. SMP framing/CRC does not by itself provide security.

## 5. Raspberry Pi library (PyPinBridge)

### 5.1 Core responsibilities

- Provide a Python interface for SMP communication with the controller over USB serial, preferably reusing an independent existing SMP transport/client library.
- Encode service requests and validate SMP/CBOR responses, handle timeouts, serial disconnection, firmware errors and unexpected resets, and serialize requests across GPIO and application services.
- Translate Raspberry Pi BCM GPIO numbers and physical BOARD header positions into discovered logical pin identifiers for the selected board profile.
- Provide a configurable pin mapping, without requiring firmware changes. Confirm that the device identity, service interface version, reported profile/revision and pin capabilities agree with the configured mapping before enabling GPIO operations. Unknown or mismatched profiles shall fail closed for RPi.GPIO emulation until an appropriate mapping is supplied; do not assume the Nano mapping applies to another board.
- Allow connection settings and the pin mapping to be configured outside application code.
- Reject unmapped, reserved or unsupported pins and operations explicitly.
- Provide access to additional controller capabilities, including analogue input, and a separate generic service interface for application operations; service contracts are documented independently of the host's GPIO map.

**PyPinBridge shall never access or fall back to the native Raspberry Pi GPIO controller**, including when the controller is unavailable or an operation is unsupported.

### 5.2 GPIO API compatibility

The objective is to minimize changes to existing Python applications using the RPi.GPIO API. For ordinary supported GPIO operations, changing the import statement should be sufficient once the connection and mapping have been configured.

Initial compatibility shall cover:

- `setmode(GPIO.BCM)` and `setmode(GPIO.BOARD)`
- `setup()` for supported inputs and outputs
- `input()` and `output()`
- `HIGH`, `LOW`, `IN`, `OUT`, `PUD_UP` and `PUD_OFF`
- `cleanup()` for pins owned by the application

Version 1.0 does not expose internal pull-down configuration, even on platforms where it exists. Requests for `PUD_DOWN` shall be rejected rather than silently accepted; an external pull-down resistor may be used with `PUD_OFF`.

RPi.GPIO-style PWM compatibility is a longer-term objective. Where supported, the initial native hardware PWM capability need not emulate arbitrary RPi.GPIO software PWM frequency requests.

Edge detection, `add_event_detect()`, `wait_for_edge()` and callbacks are longer-term compatibility requirements, not part of the initial prototype.

The Python package and import name, configuration file format and public API details remain to be finalized.

### 5.3 Compatibility limitations

USB serial introduces latency and scheduling variability. PinBridge shall not claim transparent compatibility with applications that rely on precise native GPIO timing, unsupported electrical characteristics or direct Linux GPIO device access. Timing-sensitive operations should be executed on the controller rather than by repeated host commands.

## 6. Proposed default pin mapping

The following is a proposed host-side mapping for a conventional Nano. It is a starting point for review, not a fixed protocol requirement.

| Pi BCM GPIO | Pi BOARD pin | Arduino Nano | Additional capability / usual bus role |
|---:|---:|---|---|
| 2 | 3 | A4 | ADC, I2C SDA |
| 3 | 5 | A5 | ADC, I2C SCL |
| 4 | 7 | D4 | |
| 5 | 29 | A3 | ADC |
| 8 | 24 | D10 | PWM, conventional SPI SS |
| 9 | 21 | D12 | SPI MISO |
| 10 | 19 | D11 | PWM, SPI MOSI |
| 11 | 23 | D13 | SPI SCLK, onboard LED |
| 12 | 32 | D3 | PWM, external interrupt |
| 13 | 33 | D5 | PWM |
| 17 | 11 | D2 | External interrupt |
| 18 | 12 | D6 | PWM |
| 19 | 35 | D9 | PWM |
| 22 | 15 | D8 | |
| 23 | 16 | A0 | ADC |
| 24 | 18 | A1 | ADC |
| 25 | 22 | A2 | ADC |
| 27 | 13 | D7 | |

The mapping preserves conventional I2C and SPI signal assignments, maps the conventional Pi hardware PWM pins to Nano PWM-capable pins, and prioritizes common BCM GPIO numbers for the remaining digital pins. The particular PWM and general-purpose pin assignments are provisional. Timer sharing and conflicts with Arduino timing functions or other libraries must be considered before extending PWM functionality.

Pi GPIO 0 and 1 (HAT identification), 6, 7, 14, 15, 16, 20, 21 and 26 are unmapped by default. A6 and A7 are available through the Nano-specific analogue API rather than as emulated Pi digital GPIO pins.

The default mapping is not an assertion that electrical or timing characteristics are equivalent. Alternative application-specific mappings shall be supported by PyPinBridge. This table applies only to the classic Nano profile; other boards require their own explicit mappings and may expose fewer GPIO pins. No automatic substitution is permitted for unmapped BCM/BOARD pins.

### 6.1 Integrated Nano/nRF24L01 boards

MorseR24 and Thermo55 use integrated Nano/nRF24L01 boards with D10 connected to radio CE and D9 connected to radio CSN. Other integrated board variants use D7 and D8 for the radio control signals. The latter variant's exact CE/CSN ordering shall be confirmed if needed.

D10's conventional SPI SS designation in the default map does not mean it is necessarily connected to a particular peripheral's chip-select input. The RF24 CE and CSN connections are board-specific; D11, D12 and D13 remain the conventional Nano SPI bus pins.

Support for RF24 communication and integrated-board profiles is not an initial requirement. When such boards are used, their physically connected peripheral pins must be considered before they are exposed or driven as ordinary GPIO.

## 7. Future extensions (not part of the initial prototype)

- Unsolicited edge notifications, edge detection, callbacks and waiting for edges.
- Optional local debouncing and timing functions, potentially using GPIOUtils.
- Configurable PWM frequencies, locally timed pulses and other hardware-timed operations.
- Dedicated I2C and SPI transactions.
- Custom GPIO Zero pin factory.
- Multiple controllers connected to one host.
- Additional board profiles, including integrated RF24 boards with peripheral-specific reserved pins.
- Optional core-managed software PWM, additional analogue/PWM resolutions, event subscriptions and richer service-schema discovery.
- Additional transports, including Wi-Fi (ESP8266) and BLE/Thread (MG24), subject to a separate security and session design.
- Optional controller-local RF24 operations accessible through the serial protocol.

## 8. Initial acceptance criteria

The first implementation milestone shall be demonstrable with a standard classic Nano and a host connected by USB:

1. An independent SMP client completes echo, parameters, group enumeration and metadata queries; PyPinBridge establishes a fresh session and accepts a matching board profile and GPIO interface version.
2. Configured digital outputs can be switched and digital inputs can be read, including input with internal pull-up.
3. Analogue readings and hardware PWM duty cycles can be exercised on supported pins.
4. Reserved pins, invalid modes, malformed CBOR, corrupt frames, invalid session tokens and unsupported requests are rejected without unintended hardware changes.
5. The host detects communication timeouts and unexpected controller resets, and never falls back to native Pi GPIO.
6. A small supported RPi.GPIO-style example works with the proposed or a custom host-side mapping.
7. A successful logical GPIO RESET or cleanup releases the pins under the library's control as intended; it does not reboot the microcontroller or reset application services.
8. A minimal custom service can be registered, discovered and invoked without GPIO involvement or changes to the protocol engine.
9. Flash, additional static SRAM and worst-case stack usage meet the measured Nano resource budget with a representative surrounding application.

This milestone does not require SPI, I2C, RF24, asynchronous events, firmware management, filesystem or shell services, wireless transports, or full RPi.GPIO compatibility.

Subsequent portability milestones shall exercise the same applicable protocol and ownership conformance tests on Uno, SAMD21, MG24 and ESP8266. A board is not considered supported until its profile, USB connection, reserved pins, ADC ranges, hardware PWM policy and reset/recovery behaviour have been verified on real hardware. Unsupported operations shall be tested for explicit rejection.

## 9. Open design decisions

- Verify the SMP v2 subset, the selected TinyCBOR backend and its AVR compatibility, packet-size interoperability and recovery handshake, including on the AVR toolchain and with an independent host client. See [PLATFORMS.md](PLATFORMS.md) for dependency qualification.
- Finalize the Arduino-facing transport and service registration APIs, buffer sizes and measured resource usage limits.
- Python package/import name and serial-port and mapping configuration format.
- Reconnection, output-state recovery and optional communication-loss watchdog policy.
- Final default mapping for each supported board and extent of RPi.GPIO compatibility.
- Arduino core versions, platform adapter interfaces and board-profile verification (see PLATFORMS.md).
- Test infrastructure and packaging for both libraries.
