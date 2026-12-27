# PinBridge — Requirements

**Status:** Draft, for review before implementation.

## 1. Purpose and scope

PinBridge allows a Raspberry Pi to use an external Arduino Nano as its physical GPIO controller over USB serial. The motivating use case is to continue using Raspberry Pi GPIO-based applications without exposing the Pi's native GPIO header to experimental circuits, modifying its enclosure, or risking damage from an overvoltage on a native GPIO pin.

The project consists of two independent software components:

- **PinBridge:** a lightweight Arduino C++ library (this repository).
- **PyPinBridge:** a companion Python library for the Raspberry Pi (a separate repository).

The Arduino library shall be usable by hosts other than the Raspberry Pi. Raspberry Pi-specific numbering, mapping and application compatibility belong in the Python library.

## 2. Hardware and connection

- The initial target is the classic ATmega328P-based Arduino Nano (16 MHz, 2 KB SRAM).
- The host is initially a Raspberry Pi 5, but the serial interface shall not depend on a particular Raspberry Pi model.
- The only required data connection between the Pi and the Nano is USB serial. No connection to the Pi's GPIO header is required or permitted by the architecture.
- The initial serial speed is 115200 baud.
- D0 and D1 are reserved for the Nano's serial interface and shall not be accessible as general-purpose pins.
- D2–D13 and A0–A5 are available as digital GPIO on a standard Nano. A0–A7 support analogue input; A6 and A7 do not support digital GPIO.
- The Nano's GPIO uses 5 V logic. Existing 3.3 V peripherals may still require level shifting or appropriate protection. USB does not provide galvanic isolation or protection from all electrical faults.

## 3. Arduino library

### 3.1 Design objectives

- The library shall remain small, reusable and independent of Raspberry Pi-specific concepts.
- It shall use native Arduino pin identifiers only.
- It shall use bounded, fixed-size buffers and avoid dynamic allocation for command parsing.
- It shall not block the sketch's main loop while waiting for serial input.
- It shall validate pin identifiers, pin capabilities, modes and command arguments before changing hardware state.
- Reserved or invalid pins and unsupported operations shall result in explicit errors.
- The library shall not require application-specific peripheral drivers for the initial release.

A sketch should require little more than constructing a PinBridge instance, initializing it in `setup()`, and calling its update method from `loop()`. Exact class and method signatures will be decided during implementation design.

### 3.2 Initial functional requirements

| Operation | Purpose |
|---|---|
| PING | Verify that the controller is responding. |
| VERSION | Report the supported protocol version. |
| MODE | Configure a digital input, input with internal pull-up, or output. |
| READ | Read a digital pin. |
| WRITE | Set a digital output high or low. |
| ANALOG | Read an analogue input (A0–A7). |
| PWM | Set hardware PWM duty cycle on a supported pin. |
| RESET | Restore pins controlled by PinBridge to their default input state without rebooting the microcontroller. |

The command names are provisional; detailed syntax, argument ranges and error codes will be specified separately.

The first release shall support hardware PWM duty cycle using the Nano's available PWM outputs. Arbitrary PWM frequencies and software PWM are not initial requirements.

### 3.3 Startup and reset behaviour

- On initialization, PinBridge shall not drive an output until it has been explicitly configured.
- Opening a serial connection may reset a classic Nano. The protocol shall allow the host to detect readiness and establish communication again after a reset.
- A reset shall invalidate the host's cached pin state. The host shall not assume previous pin configuration remains active.
- A logical RESET command shall affect only pins controlled by PinBridge, not reserved serial or application-specific pins.
- The desired output state on loss of communication, and any optional watchdog mechanism, remain design decisions. No claim is made that an input or output state is universally safe for every external circuit.

## 4. Serial protocol

- Human-readable, newline-delimited ASCII commands and responses.
- Every complete valid command shall produce a response containing an acknowledgement or requested result; rejected commands shall produce an explicit error.
- The protocol shall report its version so incompatible host and firmware versions can be detected.
- Malformed, excessively long and unsupported commands shall be rejected without unintended GPIO changes; the parser shall recover for subsequent commands.
- The initial protocol may use one outstanding command at a time. Asynchronous notifications and their interaction with command responses are deferred.
- The protocol shall be independent of Pi BCM numbering, physical header positions and host-side pin mapping.

## 5. Raspberry Pi library (PyPinBridge)

### 5.1 Core responsibilities

- Provide a Python interface for serial communication with the Arduino.
- Encode commands, validate responses, and handle communication timeouts, serial disconnection, firmware errors and unexpected resets.
- Translate Raspberry Pi BCM GPIO numbers and physical BOARD header positions into Nano pin identifiers.
- Provide a configurable pin mapping, without requiring firmware changes.
- Allow connection settings and the pin mapping to be configured outside application code.
- Reject unmapped, reserved or unsupported pins and operations explicitly.
- Provide access to additional Nano capabilities, including analogue input.

**PyPinBridge shall never access or fall back to the native Raspberry Pi GPIO controller**, including when the Nano is unavailable or an operation is unsupported.

### 5.2 GPIO API compatibility

The objective is to minimize changes to existing Python applications using the RPi.GPIO API. For ordinary supported GPIO operations, changing the import statement should be sufficient once the connection and mapping have been configured.

Initial compatibility shall cover:

- `setmode(GPIO.BCM)` and `setmode(GPIO.BOARD)`
- `setup()` for supported inputs and outputs
- `input()` and `output()`
- `HIGH`, `LOW`, `IN`, `OUT`, `PUD_UP` and `PUD_OFF`
- `cleanup()` for pins owned by the application

The Nano does not have a native internal pull-down. Requests for `PUD_DOWN` shall be rejected rather than silently accepted; an external pull-down resistor may be used with `PUD_OFF`.

RPi.GPIO-style PWM compatibility is a longer-term objective. The initial native hardware PWM capability need not emulate arbitrary RPi.GPIO software PWM frequency requests.

Edge detection, `add_event_detect()`, `wait_for_edge()` and callbacks are longer-term compatibility requirements, not part of the initial prototype.

The Python package and import name, configuration file format and public API details remain to be finalized.

### 5.3 Compatibility limitations

USB serial introduces latency and scheduling variability. PinBridge shall not claim transparent compatibility with applications that rely on precise native GPIO timing, unsupported electrical characteristics or direct Linux GPIO device access. Timing-sensitive operations should be executed on the Nano rather than by repeated host commands.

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

The default mapping is not an assertion that electrical or timing characteristics are equivalent. Alternative application-specific mappings shall be supported by PyPinBridge.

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
- Multiple Nanos connected to one host.
- Hardware profiles with peripheral-specific reserved pins, including integrated RF24 boards.
- Optional Nano-local RF24 operations accessible through the serial protocol.

## 8. Initial acceptance criteria

The first implementation milestone shall be demonstrable with a standard classic Nano and a host connected by USB:

1. The host establishes communication and obtains a compatible protocol version.
2. Configured digital outputs can be switched and digital inputs can be read, including input with internal pull-up.
3. Analogue readings and hardware PWM duty cycles can be exercised on supported pins.
4. Reserved pins, invalid modes and malformed commands are rejected without unintended hardware changes.
5. The host detects communication timeouts and unexpected controller resets, and never falls back to native Pi GPIO.
6. A small supported RPi.GPIO-style example works with the proposed or a custom host-side mapping.
7. A successful logical RESET or cleanup releases the pins under the library's control as intended.

This milestone does not require SPI, I2C, RF24, asynchronous events, or full RPi.GPIO compatibility.

## 9. Open design decisions

- Final serial command syntax, error codes, message size limits and readiness handshake.
- Arduino public API, buffer sizes and resource usage limits.
- Python package/import name and serial-port and mapping configuration format.
- Reconnection, output-state recovery and optional communication-loss watchdog policy.
- Final default mapping and extent of RPi.GPIO compatibility.
- Test infrastructure and packaging for both libraries.
