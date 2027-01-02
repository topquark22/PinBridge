# Validation record

[Documentation index](README.md) |
[Test procedures](TESTING.md) |
[PyPinBridge test procedures](https://github.com/topquark22/PyPinBridge/blob/main/docs/TESTING.md)

This record consolidates the observed validation results for PinBridge and
its companion Python client. It distinguishes native regression tests,
actual AVR compilation, physical hardware tests and Python installation.
A pass applies to the stated version, configuration and test environment,
not to every later release or board. An AVR compilation is not a physical
test, and a native mock is not an AVR compilation.

## 2027-01-02: PinBridge 1.2.1 development validation

PinBridge 1.2.1 is in preparation, not a tagged release. PyPinBridge
still has package version 1.1.0; its development checkout includes
the version-independent test changes and the BasicGPIO application
identity mapping. The following regression results were reproduced on
2027-01-02 with source and test inputs matching these revisions:

| Component | Revision |
|---|---|
| PinBridge | [a63ce6cdbb4758a542cdd4ca2577c105c0e8a5cc](https://github.com/topquark22/PinBridge/commit/a63ce6cdbb4758a542cdd4ca2577c105c0e8a5cc) |
| PyPinBridge | [d6d28b959f148265aac716c2a72aa9678b678e7e](https://github.com/topquark22/PyPinBridge/commit/d6d28b959f148265aac716c2a72aa9678b678e7e) |
| TinyCBOR-Embedded 1.0.0 | [c2d53bdd105a888a417d072ab2a7e48ff33ecba0](https://github.com/topquark22/TinyCBOR-Embedded/commit/c2d53bdd105a888a417d072ab2a7e48ff33ecba0) |

Linux native host, GCC/G++ 14.2.0, Python 3.12.16; the Python
dependencies were smpclient 7.5.0, smp 4.3.0, cbor2 6.3.0,
pydantic 2.13.4 and pyserial 3.5. The C/C++ foundation and controller
runners used address and undefined-behaviour sanitizers. Leak detection
was disabled because LeakSanitizer cannot operate in the restricted
test environment.

| Test | Result |
|---|---|
| PinBridge foundation | PASS: 121 independent SMP packet vectors; registry, routing and backpressure checks |
| PinBridge native controller | PASS: 116 wire transactions and 10,000 malformed-input trials |
| PyPinBridge ordinary pytest run | PASS: 51 tests; 4 native integration tests skipped by design |
| PyPinBridge native controller integration | PASS: all 4 integration tests, run separately |
| Independent smpclient regression | PASS: 92 verified transactions |
| Independent smoke path against native PTY fixture | PASS: 22 transactions |
| Firmware metadata regression | PASS: library reports 1.2.1; default application version matches library.properties |
| BasicGPIO identity regression | PASS: current and simulated next firmware versions with BasicGPIO 1.0.0, and explicit legacy mapping |
| Released PyPinBridge 1.1.0 installation | PASS: fresh PyPI virtual environment, imports, version and pip check |
| Released PyPinBridge 1.1.0 native integration | PASS: all 4 integration tests against the 1.2.1 native fixture, using the installed PyPI package |

The PyPI installation tests the already published Python distribution,
not a distribution rebuilt from the development checkout. The additional
native integration run used the published package in a fresh Python
3.12.16 virtual environment and the same firmware and integration test
sources as above, with no local Python package checkout on the import path.
See the [compatibility matrix](COMPATIBILITY.md). The simulated
next firmware version is a client test fixture, not a tested release.

The new BasicGPIO identity has not yet been exercised on a physical Nano.
No new AVR compilation, flash/static SRAM measurement or physical hardware
acceptance run for PinBridge 1.2.1 was performed in this validation.
Repeat the applicable AVR and hardware tests before claiming those results
for 1.2.1; the historical results below remain evidence for their own
versions.

## 2027-01-01: PinBridge 1.2.0

The [1.2.0 release notes](https://github.com/topquark22/PinBridge/releases/tag/1.2.0)
record:

- Native foundation and expanded registry-capacity checks passed,
  including 121 independent SMP packet vectors.
- Successful classic Nano compilation and physical operation in
  [Thermon](https://github.com/topquark22/Thermon), registering six
  named RPC methods.
- The method registry's default capacity increased from four to ten;
  on AVR the six additional entries require 36 bytes of static SRAM.

This is evidence for the expanded registry and that application, not a
repeat of the entire 1.1.0 acceptance matrix. The firmware version
metadata inconsistency in 1.2.0 is addressed in the 1.2.1 development
version. Thermon's total sketch footprint is application-specific and
is not a measurement of PinBridge alone.

## 2026-12-29: PinBridge and PyPinBridge 1.1.0 release qualification

The [PinBridge 1.1.0 release notes](https://github.com/topquark22/PinBridge/releases/tag/1.1.0),
the maintainer's release-test observations and the
[PyPinBridge independent qualification notes](https://github.com/topquark22/PyPinBridge/blob/1.1.0/tests/smpclient/README.md)
record successful testing with the classic Arduino Nano (ATmega328P),
Arduino AVR Boards 1.8.8 and TinyCBOR-Embedded 1.0.0. The historical
Python package is [PyPinBridge 1.1.0](https://pypi.org/project/PyPinBridge/1.1.0/).
The corresponding source tags are
[PinBridge 1.1.0](https://github.com/topquark22/PinBridge/tree/1.1.0)
and [PyPinBridge 1.1.0](https://github.com/topquark22/PyPinBridge/tree/1.1.0).

The recorded acceptance results below are a summary of the available
release notes and maintainer-reported results; the original detailed
issue checklists are not available in this repository record.
Unspecified individual checklist items are not assumed to have passed.

### Automated checks

| Test | Result |
|---|---|
| PinBridge foundation | PASS: 121 independent SMP packet vectors |
| PinBridge native controller | PASS: 115 wire transactions and 10,000 malformed-input trials |
| PyPinBridge ordinary pytest run | PASS: 48 tests; 4 native integration tests skipped by design |
| PyPinBridge native controller integration | PASS: 4 tests |
| Independent smpclient regression and smoke path | PASS: 92 verified and 22 additional native PTY smoke transactions |
| Python packaging and clean installations | PASS: wheel and source archive checks, pip check, and installation from PyPI reporting 1.1.0 |

The original low-level [test notes](https://github.com/topquark22/PyPinBridge/blob/1.1.0/tests/smpclient/README.md)
preserve the independent fixture's original revisions, dependency
versions, packet-boundary findings and qualification scope.

### AVR compilation and recorded footprints

All eleven firmware and companion example/diagnostic sketches were
reported compiled successfully. The following sizes were reported for
the reference 1.1.0 classic Nano builds (bytes):

| Sketch/configuration | Flash | Static SRAM | SRAM remaining after globals |
|---|---:|---:|---:|
| minimal | 16,476 | 883 | 1,165 |
| named_methods (PinBridge) | 16,424 | 881 | 1,167 |
| configurable_gpio | 16,446 | 867 | 1,181 |
| analog_gpio | 16,578 | 883 | 1,165 |
| custom_service | 16,308 | 883 | 1,165 |
| Minimal, reduced capacity | 16,476 | 841 | 1,207 |
| Custom transport build | 14,594 | 643 | 1,405 |

The other six sketches compiled successfully, with no size figures
recorded in this summary: basic_gpio, nano_foundation, the companion
rpc, named_methods and pi_gpio sketches, and led_diagnostic. The
reduced-capacity and custom-transport rows are additional build
configurations. These sizes include the Arduino core, dependency and
sketch; they do not isolate PinBridge's static memory cost. SRAM
remaining after static allocations is not measured worst-case stack
headroom. Do not apply the 1.1.0 figures to the current ten-method
configuration without a new build.

### Physical Nano and host acceptance

| Area | Recorded result |
|---|---|
| Nano foundation sketch | PASS: serial output reported PinBridge foundation: PASS |
| Discovery and session | PASS: 128-byte advertised buffer, 124-byte default independent-client limit, AVR/1.1.0 Minimal metadata |
| Digital GPIO and LED | PASS: direct and public-client blinks, actual visible LED and input levels |
| RPi.GPIO facade | PASS: BCM and BOARD blink and interactive switch-input checks on Raspberry Pi and Nano |
| Debounced basic_gpio | PASS: earlier sketch's GPIO tests (legacy application identity) |
| LED diagnostic | PASS: callback entry, requested value, stable pin readback and visible LED |
| Configurable GPIO, ADC and PWM | PASS: physical tests as reported in the 1.1.0 release notes |
| Named methods | PASS: threshold set/read, including 42, 0 and 1023 |
| RPC | PASS: addition results 42, -7, 65534 and -65536 |
| Custom application service | PASS: physical custom-service operations as reported in the 1.1.0 release notes |
| Sustained communication | PASS: recorded run of 300 reads in 6.94 seconds; not a general throughput benchmark |
| USB disconnect and recovery | PASS: interrupted active writes, NEEDS_RESYNC, further writes blocked, explicit reconnect/recovery and fresh write |

A physical callback, stable sampled pin logic and observed LED behavior
are distinct observations. These hardware results are for the tested
classic Nano sketches and host environments, not a guarantee for a
different circuit or platform. The 1.1.0 release acceptance did not
include detailed AVR stack measurement, native Windows Python
qualification or a fresh Arduino ZIP installation.

## Earlier baseline

The [PinBridge 1.0.0 release notes](https://github.com/topquark22/PinBridge/releases/tag/1.0.0)
record the 121 foundation packet vectors, 115 controller transactions,
10,000 malformed-input trials and prior physical Nano GPIO verification.
The 1.1.0 acceptance above is the more complete historical record.

## Outstanding validation and recording future results

The only qualified microcontroller target recorded here is the classic
ATmega328P Nano. Other board architectures and macOS hardware execution
are not qualified by these results. Native Windows Python hardware
execution and fresh Arduino ZIP installation were not covered by the
recorded 1.1.0 release tests. A new release or application configuration
requires its own AVR build, physical acceptance, and relevant packaging
checks. Detailed isolated static SRAM and worst-case stack measurements
on the target remain outstanding; successful AVR builds do not establish
the provisional memory budget or bound every provider callback.

Record the test date, exact source revisions or releases, environment,
board/core and build options, observed outputs and any skipped, failed
or deferred tests. For AVR builds record flash and static SRAM separately
from measured stack margin. See [Testing and hardware validation](TESTING.md)
for the reproducible procedures and memory-measurement considerations.
