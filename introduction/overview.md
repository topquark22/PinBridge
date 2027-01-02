---
title: "System overview"
permalink: /introduction/overview/
section: introduction
---

PinBridge is a lightweight Arduino C++ framework for exposing sketch-defined resources, functions and application services to a host. PyPinBridge provides the companion synchronous Python interface. Together they let the host work in terms of the application's logical interface rather than low-level microcontroller pin numbers.

## Why use PinBridge?

A microcontroller is often the natural place to manage a switch, a sensor, a display or an actuator. A host computer is often better suited to a user interface, data storage, analysis, automation or integration with other applications.

PinBridge joins those two roles without requiring the host to take ownership of the controller's pins or upload arbitrary code to it. The Arduino sketch decides exactly what can be seen or invoked from outside.

![A host running PyPinBridge communicating by USB serial with PinBridge and registered operations on an Arduino]({{ '/assets/diagrams/system-overview.svg' | relative_url }})

## What can a host do?

| Interface | Example use |
|---|---|
| Named GPIO resources | Read a debounced switch, control an LED or sample an analog input. |
| Named methods | Read a temperature, set an alarm threshold or query application state. |
| Remote procedure call (RPC) | Invoke a registered method using familiar Python keyword arguments and receive its result. |
| Custom SMP services | Define a versioned set of application-specific commands and typed payloads. |
| RPi.GPIO facade | Adapt compatible Raspberry Pi programs to mapped remote resources rather than local Pi pins. |

These interfaces share one serial connection. A sketch may offer GPIO resources, methods, both, custom services, or only the management interface.

## A different model from raw remote GPIO

The Arduino sketch defines a **named resource** such as `button`, `led` or `temperature_setpoint`. A resource may represent a physical pin, a filtered signal or an application variable. It is not necessarily a pin at all. The host discovers the resource's capabilities and calls the operations the sketch permits; it cannot access a pin simply by supplying its number.

A method such as `setThreshold` likewise executes the sketch's registered C++ handler. No Python interpreter is running on the Arduino.

## Scope and boundaries

- The current hardware target is the classic Arduino Nano with ATmega328P.
- The standard connection is USB serial. A custom byte-stream transport is possible on the firmware side, but does not change the protocol or establish network security.
- PinBridge is not a general-purpose remote code execution environment, a real-time delivery guarantee, or a replacement for the sketch's safety logic.
- Communication failure or disconnect cannot guarantee an actuator reaches a safe state. Design safe behavior into the sketch and circuit.

Continue to [Components]({{ '/introduction/components/' | relative_url }}) to see which libraries implement each part.
