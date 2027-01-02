# Installation and first connection

[Documentation index](README.md)

## Requirements

- A classic Arduino Nano with an ATmega328P and a USB serial connection.
- Arduino IDE with the Arduino AVR Boards core installed (or Arduino CLI
  with that core).
- PinBridge 1.2.1 and
  [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded)
  Arduino package version 1.0.0 or a compatible newer release (1.0.0 is
  based on upstream TinyCBOR v7.1).
- A host computer, for example a Raspberry Pi or Windows PC, with a
  compatible SMP client. [PyPinBridge](https://github.com/topquark22/PyPinBridge)
  is the companion Python library; version 1.1.0 is the intended client
  for PinBridge 1.2.1. Release numbers need not match. See the
  [compatibility matrix](COMPATIBILITY.md).

GPIOUtils is required only for the included Debounce example, not for
PinBridge itself. No Raspberry Pi GPIO hardware or library is needed
on the host. Other Arduino architectures are portability targets,
not currently qualified PinBridge boards.

## Install the Arduino libraries

### Arduino IDE (recommended)

1. Open Boards Manager and install **Arduino AVR Boards**.
2. Open Library Manager (**Sketch > Include Library > Manage Libraries**,
   or the Library Manager icon in Arduino IDE 2).
3. Search for **PinBridge** by Geoffrey T. Falk, select the desired
   released version and click Install.
4. Accept the prompt to install dependencies. PinBridge requires
   **TinyCBOR-Embedded** 1.0.0 or a compatible newer release. If it is not
   already installed, search for TinyCBOR-Embedded in Library Manager
   and install it.

No Git checkout is required. Use the documentation for the version
you install, from the [GitHub releases](https://github.com/topquark22/PinBridge/releases).
This guide describes PinBridge 1.2.1; a new release may take time to
appear in Library Manager. To try an unreleased or not-yet-indexed
version, use the manual installation below.

### Arduino CLI

If needed, install the AVR core first:

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr
```

Install PinBridge and its declared dependency:

```sh
arduino-cli lib update-index
arduino-cli lib install PinBridge
```

These commands install the latest indexed release by default. To
select a particular indexed release, use the `PinBridge@VERSION`
form, for example `arduino-cli lib install PinBridge@1.2.1` once
that version is indexed.

### Manual installation and development checkouts

For an unindexed release, download the source ZIPs for the desired
PinBridge and compatible TinyCBOR-Embedded versions and use
**Sketch > Include Library > Add .ZIP Library** for each library.
For development, use Arduino IDE's Preferences to find your sketchbook
directory and clone the repositories into its libraries subdirectory.
If switching from Library Manager to manual installation, remove or
move the existing installed copies first to avoid duplicate libraries.

For example, in Cygwin on Windows (substitute your sketchbook path):

```sh
cd /cygdrive/c/Users/yourname/Arduino/libraries
git clone https://github.com/topquark22/TinyCBOR-Embedded.git
git clone https://github.com/topquark22/PinBridge.git
```

On Linux, run the same clone commands in the sketchbook's libraries
directory. If you already have the repositories installed, update the
existing checkouts instead of cloning a second copy.

The expected layout is:

```text
Arduino/
  libraries/
    PinBridge/
      library.properties
      src/
      examples/
    TinyCBOR-Embedded/
      library.properties
      src/
        TinyCBOREmbedded.h
```

PinBridge's library.properties declares:

```properties
depends=TinyCBOR-Embedded (>=1.0.0)
```

Remove old, duplicate TinyCBOR libraries from the sketchbook's libraries
directory (move them elsewhere if you want to keep them). The old fork
and the new dependency are not interchangeable.
No generated headers, CMake build or staging script is needed for a
normal Arduino installation. Keep the default AUTO profile of
TinyCBOR-Embedded on the Nano, which selects MINIMAL. For advanced
build settings, see [Configuration](CONFIGURATION.md).

## Upload the Minimal example

1. Connect the Nano using a USB data cable.
2. Open **File > Examples > PinBridge > minimal**, or open
   [minimal.ino](../examples/minimal/minimal.ino) directly.
3. Choose **Arduino Nano** under Arduino AVR Boards, the correct
   processor (ATmega328P, or ATmega328P (Old Bootloader) if appropriate)
   and the actual serial port.
4. Verify/compile the sketch and upload it.
5. Close Arduino Serial Monitor or any other program using the port.

The sketch registers a fixed write-only resource named led, connected
to the onboard LED, and a fixed read-only resource named switch, connected
to Nano D2 with an internal pull-up. No external wiring is required for
the LED test. For the switch test, connect a normally open switch between
D2 and Nano GND (with no other circuitry connected to D2). The released
switch reads 1 and the pressed switch reads 0. These are electrical logic
levels, not a Boolean "pressed" state.

PinBridge uses 115200 baud, eight data bits, no parity, one stop bit and
no flow control. The production sketch is intentionally silent until a
framed SMP request is received; there is no ASCII command prompt.

## Connect from a Python host

Install PyPinBridge using its
[installation instructions](https://github.com/topquark22/PyPinBridge/blob/main/docs/GETTING_STARTED.md).
For example, on Linux or Raspberry Pi OS, in a directory of your choice:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install PyPinBridge
```

The client is published on [PyPI](https://pypi.org/project/PyPinBridge/);
you do not need the PyPinBridge repository to use the Python API.

Python 3.11 or later is required. On Raspberry Pi OS, use a virtual
environment instead of installing into the externally managed system
Python. On Windows, use native Windows Python, not Cygwin Python, for
the client. Cygwin is fine for Git and the firmware build scripts.

Choose the port that actually appears for your Nano: for example COM3
on Windows or /dev/ttyUSB0 or /dev/ttyACM0 on Linux. The port can change
after reconnecting the cable. Substitute your actual port in the
following Python program, which uses the public client interface.
Save it as a Python file and run it with the interpreter in which
PyPinBridge was installed:

```python
from time import sleep
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0",
               expected_app="Minimal", expected_appver="1.0.0") as bridge:
    print(bridge.application_info)
    print(bridge.gpio.resources())
    bridge.arduino.digitalWrite("led", 1)
    sleep(0.5)
    bridge.arduino.digitalWrite("led", 0)
    print(bridge.arduino.digitalRead("switch"))
```

Confirm the physical LED marked L, not the power or serial activity
LEDs. For a five-blink hardware test, download the source archive of
the [PyPinBridge release](https://github.com/topquark22/PyPinBridge/releases)
matching your installed Python package, extract it and run from its
root (or from a development checkout):

```sh
python tests/blink.py --port /dev/ttyUSB0
```

Replace the example port with the real one. This test leaves the LED
off on normal completion.

The client handles SMP framing, synchronization, service discovery and
session establishment. The names led and switch are defined by the
sketch, not the physical pin numbers. No pinMode call is needed for
these fixed resources.

Closing a connection does not turn an output off; a timeout does not
prove a write failed. See [Errors and recovery](ERRORS.md).

Next, see the [examples](EXAMPLES.md) and learn how to write your own
[GPIO provider](GPIO.md) or [named method](METHODS.md).
