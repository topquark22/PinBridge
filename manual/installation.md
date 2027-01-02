---
title: "Installation"
permalink: /manual/installation/
section: manual
---

This chapter takes you from an unconfigured host computer and microcontroller — to a working PinBridge connection. You will install the firmware and Python libraries, upload the Minimal sketch and verify the connection by blinking the Arduino's built-in LED.

You do not need to write a new sketch or connect any external components for the first test. The Arduino and the host have separate software installations; the Python package is not installed on the Arduino.

## 1. Select the hardware and versions

| Item | Requirement or reference configuration |
|---|---|
| Controller | Classic Arduino Nano (ATmega328P); the qualified reference target |
| Connection | USB **data** cable; the controller appears as a serial port |
| Arduino toolchain | Arduino IDE or Arduino CLI with the Arduino AVR Boards core |
| Firmware library | PinBridge {{ site.versions.firmware }} ({{ site.versions.firmware_status }}), or an appropriate released version |
| Firmware dependency | TinyCBOR-Embedded 1.0.0 or a compatible newer version |
| Host | Raspberry Pi OS, Linux or native Windows Python environment; macOS installation is documented but hardware execution remains unqualified |
| Python | Python 3.11 or later |
| Python library | PyPinBridge {{ site.versions.client }} |

The library version numbers are independent. The [compatibility chapter]({{ '/introduction/compatibility/' | relative_url }}) distinguishes tested configurations from portability targets and describes the scope of the 1.2.1 validation. Do not assume that a board marked AVR, or a Nano with a different MCU, has been qualified merely because it can compile a sketch.

PinBridge does not require GPIOUtils, although the Debounce example does. PyPinBridge does not need native Raspberry Pi GPIO hardware or the Arduino CBOR library.

## 2. Install on the Arduino

### Arduino IDE

1. Install the Arduino IDE and open **Boards Manager**. Install **Arduino AVR Boards**.
2. Open **Library Manager** and search for **PinBridge** by Geoffrey T. Falk.
3. Select the required released version. Accept installation of **TinyCBOR-Embedded** when prompted. If necessary, search for that library separately and install version 1.0.0.
4. Confirm that PinBridge's examples are visible under **File > Examples > PinBridge**.

Arduino's index can lag behind a GitHub release. A pre-release development version will not appear until it is released and indexed; use manual installation if you deliberately need it before then.

### Arduino CLI

If you prefer the command line, install the AVR core and the indexed library:

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib update-index
arduino-cli lib install PinBridge
```

The last command installs the latest indexed PinBridge version and its declared dependency where supported by the package index. To select a particular indexed release use `PinBridge@VERSION`, for example `PinBridge@1.2.1` once that version is indexed. If the dependency is not present, install it with `arduino-cli lib install TinyCBOR-Embedded`.

### Manual installation

Download the library archives from the [PinBridge releases](https://github.com/topquark22/PinBridge/releases) and [TinyCBOR-Embedded releases](https://github.com/topquark22/TinyCBOR-Embedded/releases) and add them through **Sketch > Include Library > Add .ZIP Library**. For development, use an explicit checkout of the desired source in the sketchbook's libraries directory. The Arduino IDE's Preferences shows your sketchbook location.

The normal library layout is:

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

On Linux, or in a suitable shell on Windows, change to your actual sketchbook's libraries directory and clone the two repositories if you do not already have them:

```sh
git clone https://github.com/topquark22/TinyCBOR-Embedded.git
git clone https://github.com/topquark22/PinBridge.git
```

A clone of the default branch is a development checkout, not necessarily the released code. Select the appropriate release tags for reproducible use. Move duplicate or historical TinyCBOR installations out of the sketchbook libraries directory to avoid ambiguous selection. The old tinycbor fork and TinyCBOR-Embedded are not interchangeable.

No CMake project, generated header, custom compiler flag or staging step is necessary for ordinary Arduino use. The default TinyCBOR-Embedded AUTO profile selects MINIMAL for the classic Nano.

## 3. Upload the Minimal sketch

Connect the Nano using the USB data cable. In the IDE:

1. Open **File > Examples > PinBridge > minimal** ([source](https://github.com/topquark22/PinBridge/blob/main/examples/minimal/minimal.ino)).
2. Select **Arduino Nano** from the Arduino AVR Boards core, the appropriate ATmega328P processor/bootloader option and the newly available serial port.
3. Verify the sketch, examine the reported flash and global-memory usage, and upload it.
4. Close Serial Monitor, Serial Plotter and any other program that has opened that port. The sketch speaks binary CBOR carried in SMP serial framing; it deliberately does not print a text prompt.

Minimal is a useful test because its interface is known:

| Resource | Actual Nano connection | Capability |
|---|---|---|
| `led` | Built-in LED marked L, D13 on the classic Nano | Fixed digital output; WRITE only |
| `switch` | D2, configured with the internal pull-up | Fixed digital input; READ only |

The application identity is `Minimal`, version `1.0.0`. The sketch sets up its own pins and starts with the LED LOW. There is no implicit remote pin table. For the initial LED test, leave all external circuitry disconnected.

## 4. Install the Python host package

Create an application directory on the host, and create a virtual environment there. Use one Python interpreter consistently for installation and execution.

### Raspberry Pi OS and Linux

On Debian-based systems, install venv support if it is missing:

```sh
sudo apt install python3-venv
```

Then, as an ordinary user:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install PyPinBridge==1.1.0
python -c "import pypinbridge; print(pypinbridge.__version__)"
python -m pip check
```

The output should include `1.1.0` and no broken requirements. The version pin makes this guide reproducible; if a later release is appropriate, select it deliberately according to the compatibility policy. Do not use `sudo pip` or bypass an externally managed environment restriction. On macOS, use the same commands with a suitable native Python installation.

### Windows

Use native Windows CPython, not Cygwin Python; installation can fail on the latter's ABI. For example, with Python 3.12 and the Windows Python launcher installed, in PowerShell:

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install PyPinBridge==1.1.0
.\.venv\Scripts\python.exe -c "import pypinbridge; print(pypinbridge.__version__)"
.\.venv\Scripts\python.exe -m pip check
```

You can invoke that interpreter directly for every command, or activate the environment using its supported PowerShell activation script if permitted by your execution policy. There is no need to change policy just to run PyPinBridge. Cygwin can still be used for Git and firmware work.

When later examples use `python`, substitute your virtual environment's Python if it is not activated.

### Install from source instead

Ordinary use does not require a source checkout. If you are developing the client, download the appropriate [source archive](https://github.com/topquark22/PyPinBridge/releases) or clone [PyPinBridge](https://github.com/topquark22/PyPinBridge), enter its root directory and use your environment to install it:

```sh
python -m pip install .
# Or, for an editable development installation with test tools:
python -m pip install -e ".[test]"
```

The package's runtime dependencies are installed automatically; see the [configuration chapter]({{ '/manual/configuration/' | relative_url }}) for the pinned reference versions. When using examples and hardware test scripts from a source archive, select the archive matching the installed package or explicitly use a development checkout. The installed Python library need not be rebuilt to use PinBridge 1.2.1.

## 5. Find the serial port

Use the port assigned to the actual controller, not an example from somebody else's system.

| Host | Typical port name | Where to look |
|---|---|---|
| Windows | COM3, COM6, etc. | Arduino IDE or Device Manager |
| Linux / Raspberry Pi OS | /dev/ttyUSB0 or /dev/ttyACM0 | Arduino IDE or device files |
| macOS | /dev/cu.usbserial… or /dev/cu.usbmodem… | Arduino IDE or device files |

For Linux, compare the device names with the board unplugged and plugged in:

```sh
ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

If the port exists but is not accessible, see [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}). On Raspberry Pi OS or another distribution using the dialout group for serial access, a normal user who has permission to administer the system may add their own account to that group, then log out and back in. Do not run the host application as root merely to avoid configuring access.

The default connection is **115200 baud, 8N1, no flow control**.

## 6. Make the first connection

Save the following as `first_blink.py` and substitute your actual port (for example `"COM6"` on Windows). Keep the expected identity as shown if you uploaded Minimal.

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    print("Device:", bridge.device_info)
    print("Application:", bridge.application_info)
    print("Resources:", bridge.gpio.resources())

    for _ in range(5):
        bridge.arduino.digitalWrite("led", bridge.arduino.HIGH)
        sleep(0.5)
        bridge.arduino.digitalWrite("led", bridge.arduino.LOW)
        sleep(0.5)
```

Run it using your virtual environment:

```sh
python first_blink.py
```

You should see device metadata, the Minimal application identity and the registered resources, followed by five visible blinks of the built-in LED. Watch the LED marked **L**, not the power, TX or RX indicators. The final successful write sets it LOW. The exact printed library version depends on the firmware you selected.

The context manager opens and discovers the controller on entry and closes the connection on exit. No remote `pinMode` call is required for the fixed LED. Closing the connection is not an additional write or release operation; if an exception occurs, do not assume that the last requested level was restored.

### Read the switch

For a simple bench test, disconnect power before adding wiring. Connect a normally open switch between Nano D2 and Nano GND only, without any external voltage or other D2 circuitry. Reconnect USB. This sketch has already enabled the internal pull-up.

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="Minimal",
               expected_appver="1.0.0") as bridge:
    print(bridge.arduino.digitalRead("switch"))
```

Run with the switch released, then with it pressed. Expect a logic 1 when released and 0 when pressed; those values describe the electrical level, not a Boolean "pressed" flag. Opening serial again may reset the controller, so allow the client's startup sequence to complete.

## 7. Verify the installation

At this point you should be able to answer all of the following:

- Which library version did you compile and which Python package version did you install?
- Which serial port belongs to the Nano?
- Does the connected sketch report the expected application identity?
- Are both resources advertised with the expected capabilities?
- Did you observe the physical LED and the expected input levels?

If you wish to use the existing test runner, download the matching PyPinBridge [release source archive](https://github.com/topquark22/PyPinBridge/releases), extract it, and run `python tests/blink.py --port /dev/ttyUSB0` from its root with the actual port. The Python API does not require this source archive for normal use.

For connection errors or an LED that acknowledges but does not visibly blink, see [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}). The next chapter explains how to store connection settings and application contracts in reusable [configuration]({{ '/manual/configuration/' | relative_url }}).
