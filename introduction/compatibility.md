---
title: "Compatibility"
permalink: /introduction/compatibility/
section: introduction
---

A compatible installation needs an appropriate firmware build, a host client that supports the relevant service contracts, and a sketch that exposes the application interface the host expects. Equal library release numbers are neither necessary nor sufficient.

## Library combinations

| PinBridge | PyPinBridge | Qualification |
|---|---|---|
| 1.0.0 | 1.0.0 | Initial release baseline; earlier native and physical Nano GPIO testing recorded. |
| 1.1.0 | 1.1.0 | Native regression, AVR builds and physical Nano/host release acceptance recorded. |
| 1.2.0 | 1.1.0 | Compatible private contracts; expanded method registry compiled and exercised in Thermon. Not a repeat of all 1.1.0 tests. |
| 1.2.1 (in preparation) | 1.1.0 (released) | Intended combination. All four native integration tests passed using the installed PyPI package. AVR builds and physical 1.2.1 acceptance remain outstanding. |

These releases use SMP v2, metadata and GPIO contracts 2.0, and named methods contract 1.0. Other combinations within the same contract family are expected to work where the APIs and sketch interfaces overlap, but have not all been separately qualified. Older numeric-pin contracts are not supported by the current client.

## Hardware and host platforms

| Platform | Status |
|---|---|
| Classic Arduino Nano (ATmega328P) | Primary hardware target; historical physical acceptance using Arduino AVR Boards 1.8.8 and TinyCBOR-Embedded 1.0.0. |
| Other AVR boards | Not separately qualified. |
| XIAO SAMD21, XIAO MG24, LoLin NodeMCU ESP8266 | Planned portability targets, not currently qualified. |
| Raspberry Pi OS / Linux | Historical physical Pi/Nano acceptance and Linux native integration. |
| Native Windows CPython | Documented installation path; native Windows Python hardware qualification is not recorded. |
| macOS | Documented installation path; hardware execution is not yet qualified. |
| Cygwin | Suitable for Git and firmware build scripts; Cygwin Python is not supported by the current dependency toolchain. |

Python 3.11 or later is required. The current native validation used Python 3.12.16. Use a virtual environment, particularly on Raspberry Pi OS.

## Dependencies and examples

PinBridge declares TinyCBOR-Embedded version 1.0.0 or greater. Version 1.0.0 is the qualified reference; newer versions should be verified. PyPinBridge's runtime dependencies are pinned by its [package metadata](https://github.com/topquark22/PyPinBridge/blob/main/pyproject.toml).

An example may have requirements beyond wire compatibility: a newer Arduino API, a newer Python convenience API, an optional library or a specific sketch identity and wiring. Use the relevant example source and instructions for the chosen releases.

## Authoritative results

This page summarizes the January 2, 2027 documentation and test record. For exact source revisions, test environments, AVR memory measurements and outstanding acceptance tests, consult:

- [Versioning and compatibility policy](https://github.com/topquark22/PinBridge/blob/main/docs/COMPATIBILITY.md)
- [Validation record](https://github.com/topquark22/PinBridge/blob/main/docs/VALIDATION.md)
- [PinBridge releases](https://github.com/topquark22/PinBridge/releases)
- [PyPinBridge releases](https://github.com/topquark22/PyPinBridge/releases) and [PyPI](https://pypi.org/project/PyPinBridge/)

Do not infer that historical acceptance of one version or board constitutes hardware qualification of a new version or a different circuit.
