# Installation and first connection

[Documentation index](README.md)

## Requirements

- A classic Arduino Nano with an ATmega328P or a LoLin NodeMCU V3
  (ESP8266), with a USB serial connection.
- Arduino IDE or Arduino CLI with the appropriate Arduino board core:
  Arduino AVR Boards for Nano, or the ESP8266 core (see [ESP8266](ESP8266.md)).
- PinBridge 0.2.0 and
  [TinyCBOR-Embedded](https://github.com/topquark22/TinyCBOR-Embedded)
  Arduino package version 1.0.0, based on upstream TinyCBOR v7.1.
- A host computer, for example a Raspberry Pi or Windows PC, with a
  compatible SMP client. [PyPinBridge](https://github.com/topquark22/PyPinBridge)
  is the companion Python library.

GPIOUtils is required only for the included Debounce example, not for
PinBridge itself. No Raspberry Pi GPIO hardware or library is needed
on the host. ESP8266 support is preliminary; other Arduino architectures
remain portability targets, not currently qualified PinBridge boards.

## Install the Arduino libraries

Use Arduino IDE's Preferences to find your sketchbook directory. Clone
the repositories into its libraries subdirectory, or use
**Sketch > Include Library > Add .ZIP Library** with ZIPs downloaded from
the respective repositories.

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
depends=TinyCBOR-Embedded (=1.0.0)
```

Install TinyCBOR-Embedded manually while it is not available in Arduino
Library Manager. Remove old, duplicate TinyCBOR libraries from the
sketchbook's libraries directory (move them elsewhere if you want to keep
them). The old fork and the new dependency are not interchangeable.
No generated headers, CMake build or staging script is needed for a
normal Arduino installation. Keep the default AUTO profile of
TinyCBOR-Embedded on the Nano, which selects MINIMAL.

## Upload the Minimal example

The instructions below describe the Nano. For NodeMCU board selection,
pin assignments and validation, see [ESP8266](ESP8266.md).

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
For example, in the PyPinBridge checkout on Linux or Raspberry Pi OS:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -e .
```

Python 3.11 or later is required. On Raspberry Pi OS, use a virtual
environment instead of installing into the externally managed system
Python. On Windows, use native Windows Python, not Cygwin Python, for
the client. Cygwin is fine for Git and the firmware build scripts.

Choose the port that actually appears for your board: for example COM3
on Windows or /dev/ttyUSB0 or /dev/ttyACM0 on Linux. The port can change
after reconnecting the cable. From the PyPinBridge checkout:

```sh
python tests/blink.py --port /dev/ttyUSB0
```

This requests five visible blinks of the onboard LED and leaves it off
on normal completion. Confirm the physical LED, not the power or serial
activity LEDs. Replace the example port with the real one.

Equivalently, use the public client interface:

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

The client handles SMP framing, synchronization, service discovery and
session establishment. The names led and switch are defined by the
sketch, not the physical pin numbers. No pinMode call is needed for
these fixed resources.

Closing a connection does not turn an output off; a timeout does not
prove a write failed. See [Errors and recovery](ERRORS.md).

Next, see the [examples](EXAMPLES.md) and learn how to write your own
[GPIO provider](GPIO.md) or [named method](METHODS.md).
