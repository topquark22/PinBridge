---
title: "Tutorials"
permalink: /tutorials/
section: tutorials
---

These eleven hands-on projects introduce PinBridge and PyPinBridge in increasing order of sophistication. Each is a complete bench project with an Arduino sketch, host program, wiring instructions where needed, expected results and experiments. Start at the beginning if you are new to PinBridge; the chapters build on the concepts, not on a shared installation of one particular sketch.

## Before starting

Use the classic Arduino Nano (ATmega328P) and USB data cable as the reference hardware. Follow [Installation]({{ '/manual/installation/' | relative_url }}) to install PinBridge and TinyCBOR-Embedded on the Arduino side and PyPinBridge in a Python virtual environment. See [Compatibility]({{ '/introduction/compatibility/' | relative_url }}) for the current qualification status; the documentation tracks firmware {{ site.versions.firmware }} ({{ site.versions.firmware_status }}) and client {{ site.versions.client }}.

For each tutorial, create a new sketch, select the correct Nano processor/bootloader and serial port, verify and upload it, and close Serial Monitor before opening Python. Change the program's PORT to the actual device. Disconnect USB power while changing wiring; these projects are low-voltage bench experiments, not mains or safety-critical controllers.

## Projects

1. [Call a C++ function from Python]({{ '/tutorials/first-rpc/' | relative_url }}) — Invoke an ordinary Arduino function with keyword arguments and receive a result.
2. [Control an LED from the host]({{ '/tutorials/remote-led/' | relative_url }}) — Expose a fixed digital output and blink it from Python.
3. [Read a push button]({{ '/tutorials/remote-button/' | relative_url }}) — Read an active-low input and mirror it to the LED.
4. [Wrap a C++ object]({{ '/tutorials/object-state/' | relative_url }}) — Read and change sketch-owned state through validated methods.
5. [Potentiometer and PWM]({{ '/tutorials/analog-pwm/' | relative_url }}) — Read an analog value and use it to control LED brightness.
6. [Debounce a switch on the Arduino]({{ '/tutorials/debounced-switch/' | relative_url }}) — Use GPIOUtils to expose a stable switch input and count presses.
7. [Migrate an RPi.GPIO program]({{ '/tutorials/rpi-gpio-migration/' | relative_url }}) — Map logical Raspberry Pi GPIO numbers to named Arduino resources.
8. [Autonomous control with remote configuration]({{ '/tutorials/autonomous-control/' | relative_url }}) — Keep timing and local control in the sketch; configure it from Python.
9. [Define a custom SMP service]({{ '/tutorials/custom-smp-service/' | relative_url }}) — Register a versioned group with command IDs and a typed client wrapper.
10. [Recover from a disconnect or reset]({{ '/tutorials/session-recovery/' | relative_url }}) — Reopen the connection, obtain new handles and reconcile state.
11. [Remote temperature monitor]({{ '/tutorials/temperature-monitor/' | relative_url }}) — Combine local sampling, a configurable temperature alarm and host monitoring.
