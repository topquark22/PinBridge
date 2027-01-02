---
title: "User manual"
permalink: /manual/
section: manual
---

The manual takes the reader from a first installation through the design and use of a complete PinBridge application. Read the chapters in order for a progressive introduction, or use the sidebar to look up an individual topic. The examples specify the sketch, identity and supported operations they require.

## Chapters

- [Installation]({{ '/manual/installation/' | relative_url }}) — Prepare the Arduino toolchain, install PinBridge and its CBOR dependency, create a Python environment, and establish a first connection.
- [Configuration]({{ '/manual/configuration/' | relative_url }}) — Set serial connection parameters, sketch identity, resource mappings and resource limits using code or TOML.
- [Communication]({{ '/manual/communication/' | relative_url }}) — Understand serial framing, discovery, sessions, packet capacity, errors and recovery.
- [Named GPIO resources]({{ '/manual/gpio/' | relative_url }}) — Register logical GPIO resources and providers, discover their capabilities, and perform fixed or configurable digital, analog and PWM operations.
- [Named methods]({{ '/manual/methods/' | relative_url }}) — Design and register sketch-level method contracts, validate arguments, and return typed results.
- [Remote procedure calls]({{ '/manual/rpc/' | relative_url }}) — Use named methods from Python with explicit calls, the RPC proxy and the RPC context manager.
- [Custom services]({{ '/manual/custom-services/' | relative_url }}) — Define service names and versions, command IDs, operation semantics, typed payloads and matching host calls.
- [Raspberry Pi integration]({{ '/manual/raspberry-pi/' | relative_url }}) — Map BCM and BOARD channels to remote resources and adapt compatible RPi.GPIO programs without using native Pi GPIO.
- [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}) — Isolate installation, serial, identity, capability and session errors; diagnose uncertain operations and hardware behavior.

For precise implementation details, the current [Arduino documentation](https://github.com/topquark22/PinBridge/blob/main/docs/README.md) and [Python documentation](https://github.com/topquark22/PyPinBridge/blob/main/docs/README.md) are available as implementation references.
