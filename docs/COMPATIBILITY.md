# Versioning and compatibility

[Documentation index](README.md) | [Validation record](VALIDATION.md)

PinBridge (Arduino firmware library) and
[PyPinBridge](https://github.com/topquark22/PyPinBridge) (Python host
library) have independent release versions. They need not have matching
version numbers or release dates. For the upcoming PinBridge 1.2.1
release, the companion Python package is the already published
PyPinBridge 1.1.0. Compatibility depends on the protocols, service
contracts and sketch interface actually used, not equality of release
tags.

## Version identifiers

| Layer | Current version or identity | Meaning |
|---|---|---|
| PinBridge | 1.2.1 (in preparation) | Arduino library release; `lib` in device metadata |
| PyPinBridge | 1.1.0 | Python package release; `pypinbridge.__version__` |
| TinyCBOR-Embedded | 1.0.0 reference dependency | Independent Arduino library; PinBridge declares >=1.0.0 |
| SMP | v2 (encoded header version 1) | Standard management envelope, commands and serial framing |
| Metadata | `org.pinbridge.metadata` 2.0 (group 65) | Device/application information, contract discovery and session establishment |
| Named GPIO | `org.pinbridge.gpio` 2.0 (group 64) | Optional named-resource operations and capabilities |
| Named methods | `org.pinbridge.methods` 1.0 (group 66) | Optional method discovery and invocation |
| Custom services | Sketch-defined names and major/minor versions (groups 256–65535) | Application-specific commands and payload schemas |
| Sketch application | Sketch-defined `app` and `appver` | Identity of the application interface, including resource names, methods and their semantics |

The device's architecture and library release are informational. They
do not establish compatibility, identify a particular physical board
or authenticate it. GPIOUtils, when used by the Debounce example, also
has an independent release version; it is not a PinBridge dependency.

## Compatibility rules

- Each library uses its own major.minor.patch release sequence: patch
  releases for corrections, minor releases for backward-compatible
  additions and major releases for incompatible changes to supported
  public interfaces. Internal implementation changes need not change
  a wire contract. A firmware-only or client-only change need not
  trigger a release of the other library.
- Check the SMP envelope and framing separately from service contracts.
  The current client implements SMP v2 and requires standard groups
  0 and 10 and metadata group 65 with its expected contract name and
  major version. GPIO and named methods are optional; when discovered
  or used, their group, name and major must be supported.
- Private service contracts have independent major/minor versions.
  Increment the major for incompatible changes to existing commands,
  fields or semantics. Increment the minor for compatible additions;
  existing commands must retain their meaning. New services have their
  own versions. A host accepts compatible newer minor versions using
  only the semantics it understands. PyPinBridge's built-in checks
  require the stated majors above and accept newer minors; its custom
  service lookup requires the requested name, exact major and at least
  the requested minor. Specify a group if the identity is ambiguous.
  A numeric group alone does not establish the custom service contract.
- The earlier numeric-pin GPIO/metadata v1 contracts are incompatible
  with the current named-resource client. There is no automatic
  translation.
- A sketch should declare its own stable name and interface version
  using `setApplicationInfo()`. Keep this identity stable across library
  upgrades that do not change the sketch contract. Change it when the
  exposed application's interface changes incompatibly, and update
  dependent clients and mappings deliberately. Without an explicit
  declaration, the firmware defaults to `PinBridge` and its own library
  version, so a library upgrade can change the reported application
  version even though the service contracts are unchanged.
- PyPinBridge checks expected application names and versions exactly
  (not as a version range). Mapped GPIO and named-method invocation
  require explicit confirmation of the application identity. Resource
  names, capabilities, method operations, and application-specific
  argument/result schemas must also be appropriate. Custom service
  lookup checks its own contract; discovery does not describe every
  application command or schema.

See the [wire protocol](PROTOCOL.md), [Arduino API](API.md) and
[PyPinBridge client API](https://github.com/topquark22/PyPinBridge/blob/main/docs/CLIENT.md)
for the implemented checks.

## Library compatibility matrix

These are known combinations, not a requirement to install equal
versions. Consult the [validation record](VALIDATION.md) for the exact
scope, source revisions, environments and outstanding tests.

| PinBridge | PyPinBridge | SMP / GPIO / metadata / methods | Status |
|---|---|---|---|
| 1.0.0 | 1.0.0 | 2 / 2.0 / 2.0 / 1.0 | Initial release baseline; earlier native and physical Nano GPIO tests recorded |
| 1.1.0 | 1.1.0 | 2 / 2.0 / 2.0 / 1.0 | Native, AVR build and physical Nano/host acceptance recorded |
| 1.2.0 | 1.1.0 | 2 / 2.0 / 2.0 / 1.0 | Compatible contracts; expanded method registry compiled and exercised in Thermon; not a full repeat of 1.1.0 tests |
| 1.2.1 (upcoming) | 1.1.0 (published) | 2 / 2.0 / 2.0 / 1.0 | Intended combination; native integration with the installed PyPI package passes; AVR build and physical acceptance still outstanding |

The 1.0.0 and 1.1.0 releases support the same private wire contract
majors. Other cross-version combinations within this contract family
are expected to interoperate for the features and sketch contracts
they share, but are not separately qualified here. PyPinBridge 1.0.0
does not provide the 1.1.0 keyword-argument RPC convenience API, and
newer sketches using ResourceBuilder require PinBridge 1.1.0 or later.
Wire compatibility does not imply that every example compiles with
an older C++ library or runs with an older Python API.

### Upgrading to PinBridge 1.2.1

PinBridge 1.2.0 incorrectly reports library version 1.1.0 in device
metadata, and reports that same version for the default sketch
identity. PinBridge 1.2.1 corrects the library metadata. It also gives
the included `basic_gpio` Debounce sketch the explicit identity
`BasicGPIO`, version `1.0.0`; the 1.1.0 and 1.2.0 released versions of
that sketch report `PinBridge`, version `1.1.0`. Use the expected
identity for the sketch actually uploaded, updating any mapping
or client configuration after checking the interface. The current
PyPinBridge development hardware test supports both via
`--sketch basic_gpio` and `--sketch basic_gpio_legacy`; the published
1.1.0 source archive predates those test changes. Its installed
Python API already supports explicit application identity checks.

No SMP or built-in private service version changes are required for
these corrections. A new PyPinBridge distribution is not required
to use the 1.2.1 firmware.

## Platform and dependency matrix

| Component | Supported or reference configuration | Qualification |
|---|---|---|
| Arduino board/core | Classic Nano, ATmega328P; AVR Boards 1.8.8 reference | Historical native, AVR build and physical acceptance; see per-release results above |
| Other AVR boards | Not separately qualified | No board-support claim merely from the AVR architecture |
| XIAO SAMD21, XIAO MG24, LoLin NodeMCU ESP8266 | Planned portability targets | Not qualified |
| Other microcontroller architectures | Not qualified | An architecture metadata string alone is not a support claim |
| Firmware CBOR dependency | TinyCBOR-Embedded >=1.0.0 | 1.0.0 used for reference tests; newer releases require verification |
| Python interpreter | CPython 3.11 or later | Package requirement; current native regression uses 3.12.16 |
| Raspberry Pi OS / Linux | Native Python and USB serial; virtual environment recommended | Historical physical Pi/Nano acceptance and Linux native integration |
| Windows | Native Windows CPython and USB serial | Installation path documented; native Windows Python hardware qualification not recorded |
| macOS | Native Python and USB serial | Installation path documented; hardware execution not yet qualified |
| Cygwin | Git and firmware build tools on Windows | Cygwin Python is not supported by the current dependency toolchain |
| Python dependencies | Versions pinned in PyPinBridge's `pyproject.toml` | Installed automatically; see the validation record for tested versions |

PyPinBridge does not use the host's physical GPIO hardware. Raspberry
Pi GPIO libraries and TinyCBOR are not required on the Python host.
A compatible transport, board build, sketch contract and available
resources remain necessary, regardless of the host operating system.

## Release checklist

For each release, independently:

- PinBridge: synchronize its version in `library.properties` and
  `src/PinBridge.cpp` with its own intended tag; verify device metadata
  and the default/explicit application identities in regression tests.
  Repeat the relevant native tests, AVR builds and physical checks.
- PyPinBridge: synchronize its own intended tag with
  `pypinbridge.__version__`; setuptools derives the package version
  from that literal. Follow the
  [packaging guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/PACKAGING.md)
  for wheel/source archive checks and clean installations. Do not
  republish an existing package version.
- Test the compatible companion release(s), including cross-project
  discovery and invocation. Record actual source or package versions,
  dependencies, platform, board/core and any deferred tests in the
  [validation record](VALIDATION.md), and update this matrix as needed.
- Document changed APIs, private contract versions, dependency or
  platform requirements, and sketch identity or mapping changes in
  the release notes. State which companion versions were actually
  tested and which combinations have not been qualified.

Publish only the library that needs a release; do not create a
synchronized tag or package solely to make the version numbers match.
