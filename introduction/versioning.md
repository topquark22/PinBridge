---
title: "Versioning policy"
permalink: /introduction/versioning/
section: introduction
---

PinBridge and PyPinBridge are released independently. A new firmware library release does not by itself imply a new Python package release, and matching library version numbers are not a compatibility requirement.

The authoritative engineering policy is maintained in [PinBridge's compatibility document](https://github.com/topquark22/PinBridge/blob/main/docs/COMPATIBILITY.md). This chapter explains how to apply it when selecting or upgrading components.

## Independent versions

| Identifier | Reference value | What it describes |
|---|---|---|
| PinBridge | {{ site.versions.firmware }} ({{ site.versions.firmware_status }}) | Arduino C++ library release; reported as `lib` in device metadata. |
| PyPinBridge | {{ site.versions.client }} | Python package version; exposed as `pypinbridge.__version__`. |
| TinyCBOR-Embedded | 1.0.0 reference | Independent Arduino dependency release. |
| SMP | v2 | Standard wire protocol; encoded header version field is 1. |
| Metadata service | 2.0 | Contract for group 65. |
| GPIO service | 2.0 | Named resource contract for group 64. |
| Methods service | 1.0 | Named method contract for group 66. |
| Custom service | Defined by the sketch or service library | Contract name and major/minor version. |
| Sketch | Defined by the application | Exact application name and application version (`app`, `appver`). |

## Library and service releases

Each library uses its own major, minor and patch release sequence: patches correct issues, minor releases add compatible functionality, and major releases introduce incompatible public interface changes.

A service contract has its own major and minor versions. Changing existing command or field semantics incompatibly requires a new contract major; compatible additions can increment its minor. PyPinBridge checks supported built-in service names and majors. Custom service lookup uses a name, exact major and minimum minor, with a group identifier if needed to disambiguate.

The SMP version is separate from both. It does not change just because a library or private service is updated.

## Sketch identities

A sketch should declare a stable application identity with `setApplicationInfo("MySketch", "1.0.0")`. A client that requires a particular sketch confirms the expected name and version exactly. Mapped GPIO and named method calls require explicit confirmation. This reduces the risk of a client invoking a valid instruction against the wrong application contract.

Without an explicit identity, firmware reports the default application name `PinBridge` and its library version. Updating the firmware can therefore change the default identity even when the wire contracts do not change.

## The 1.2.1 transition

PinBridge 1.2.0 reports `lib` as 1.1.0. The upcoming 1.2.1 release corrects that metadata and gives the Debounce `basic_gpio` example its own application identity: `BasicGPIO`, version `1.0.0`. The versions of that sketch released with PinBridge 1.1.0 and 1.2.0 report the default `PinBridge`, version `1.1.0`.

A client configuration should expect the identity of the actual uploaded sketch. This is not a change to the SMP or built-in private service contract versions. The released PyPinBridge 1.1.0 package already supports the required checks.

See [Compatibility]({{ '/introduction/compatibility/' | relative_url }}) for the current release pair and validation scope.
