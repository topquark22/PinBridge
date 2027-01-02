---
title: "Workbook"
permalink: /workbook/
section: workbook
---

The workbook presents engineering problems rather than step-by-step recipes. The [Tutorials]({{ '/tutorials/' | relative_url }}) demonstrate the individual APIs; here you decide how to combine them into an application.

Each project contains the functional requirements, equipment and wiring, observable acceptance tests, and graduated hints. A complete reference implementation is linked separately at the end of each exercise. Attempt the design and tests yourself before comparing solutions. Alternative solutions that meet the contract and tests are encouraged.

## How to work through an exercise

1. Review the indicated tutorials and [User manual]({{ '/manual/' | relative_url }}). Install the firmware dependencies and Python client as described in [Installation]({{ '/manual/installation/' | relative_url }}).
2. Design the local controller algorithm, application identity, named resources and/or method/service contract before writing code. Identify which operations are owned by the sketch and which by the host.
3. Build only low-voltage bench hardware as specified; disconnect power before wiring. Verify the sketch with the correct classic Nano processor/bootloader and review flash and SRAM usage. Use your actual serial port and close other serial owners.
4. Run the acceptance tests and record the actual results, observations and faults (pass, fail, or not run). Acknowledge uncertain outcomes, don't silently retry writes, and reconcile state after reconnect.
5. Read the hints in order if you get stuck, then compare your solution against the separate reference after testing. The reference solutions are example designs; they require verification on your actual hardware.

## Projects

1. [Reaction-time tester]({{ '/workbook/reaction-time/' | relative_url }}) — Measure a physical response locally and analyze a series of trials on the host.
2. [Electronic combination lock]({{ '/workbook/combination-lock/' | relative_url }}) — Implement a local input state machine, timeout and remotely configurable combination.
3. [Light intensity logger]({{ '/workbook/light-logger/' | relative_url }}) — Calibrate a relative light sensor and record time-series data.
4. [Traffic light simulator]({{ '/workbook/traffic-lights/' | relative_url }}) — Schedule mutually exclusive outputs and a latched pedestrian request without blocking.
5. [Device endurance tester]({{ '/workbook/endurance-tester/' | relative_url }}) — Run repeated output cycles locally, verify feedback and latch a fault.
6. [Environmental monitoring station]({{ '/workbook/environment-station/' | relative_url }}) — Combine two analog inputs, adjustable sampling and local alerts with historical logs.
7. [Multi-controller monitoring system]({{ '/workbook/multi-controller/' | relative_url }}) — Manage independent PinBridge sessions, identities and failures on a single host.
8. [Oven temperature monitor and range alert]({{ '/workbook/oven-monitor/' | relative_url }}) — Combine preheat recognition, temperature-range monitoring, fault handling and recovery.

## Reference solutions

[Open the separate reference solutions index]({{ '/workbook/solutions/' | relative_url }}).
