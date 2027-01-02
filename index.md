---
title: "PinBridge documentation"
permalink: /
section: home
---

PinBridge connects host software to an Arduino sketch's explicitly defined interface. It lets a Python application read named signals, control outputs and invoke application methods while the microcontroller retains ownership of its hardware and real-time logic.

This site is the combined documentation for [PinBridge](https://github.com/topquark22/PinBridge) and [PyPinBridge](https://github.com/topquark22/PyPinBridge).

## Start here

- [Introduction]({{ '/introduction/' | relative_url }}) — understand the system, its parts, and the design principles behind it.
- [User manual]({{ '/manual/' | relative_url }}) — a topic-by-topic guide to installation, configuration, GPIO, RPC and services.
- [Tutorials]({{ '/tutorials/' | relative_url }}) — guided projects for learning by building.
- [Workbook]({{ '/workbook/' | relative_url }}) — practical exercises and experiments.
- [Reference]({{ '/reference/' | relative_url }}) — precise API and protocol documentation, with links to the current engineering references.

## Current release context

This documentation is being prepared for PinBridge {{ site.versions.firmware }}. PyPinBridge {{ site.versions.client }} is the released companion client. The two libraries have independent release versions. See the [compatibility matrix]({{ '/introduction/compatibility/' | relative_url }}) for what has actually been validated.

The introductory material and user manual are available now. Tutorials, workbook exercises and consolidated reference chapters will be added in later stages; their outlines and current engineering references are already linked.
