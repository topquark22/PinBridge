---
title: "Raspberry Pi integration"
permalink: /manual/raspberry-pi/
section: manual
---

PyPinBridge includes a deliberately limited RPi.GPIO-compatible facade. It lets a compatible Python program keep familiar digital GPIO calls while running the actual input/output operations on an Arduino over USB serial.

The facade does **not** control the Raspberry Pi's physical GPIO header. The Python host may be a Raspberry Pi or another supported platform; its BCM and BOARD channel numbers are logical identifiers translated through application-specific configuration.

## Decide whether a program can be migrated

In many simple programs the application changes amount to replacing the import and supplying a mapping:

```python
# Before:
import RPi.GPIO as GPIO

# After:
import pypinbridge.GPIO as GPIO
```

That works only for code using the supported subset. Check the whole application for assumptions about local GPIO timing, physical pin numbers, pull-down resistors, PWM frequency objects or edge-event callbacks.

| Supported subset | Not supported by the facade |
|---|---|
| BCM and BOARD channel numbering | Direct access to local Pi header pins |
| setup, input, output, cleanup | Automatic mapping of Arduino physical pin numbers |
| Digital input, output; PUD_OFF and PUD_UP | PUD_DOWN, arbitrary pull choices |
| Scalar and supported sequential list/tuple operations | Atomic batch or simultaneous pin operations |
| setwarnings (Boolean preference, no-op) | GPIO.PWM objects, event detection/callbacks, wait_for_edge, gpio_function |

The native and Arduino-style PinBridge APIs provide normalized analog read and PWM duty operations. They are not the RPi.GPIO frequency/duty-cycle object API. For timing-sensitive work, implement the required logic in the controller and expose its result or method; do not rely on serial polling to emulate local edge interrupts.

## Connect the two devices

First complete [Installation]({{ '/manual/installation/' | relative_url }}) on your chosen host, including a native Python virtual environment and the Minimal sketch on the classic Nano. Connect the Nano to the host via USB serial using a data cable. Do **not** wire its D2 or D13 pins to the Pi header. For the introductory LED test, no external circuitry is needed.

For the switch input, attach a normally open switch between Nano D2 and Nano GND with no other circuit connected to D2; disconnect power before adding wiring. Minimal configures D2 with an internal pull-up and uses the built-in LED on D13 as its digital output. Observe that D2 reads HIGH with the switch open and LOW with it pressed.

## Mapping channels to resources

The mapping is a contract about what a logical Pi channel means to this application.

| Program BCM channel | Program BOARD channel | Remote resource | Nano connection in Minimal |
|---:|---:|---|---|
| 17 | 11 | switch | D2, fixed input with pull-up |
| 18 | 12 | led | D13, built-in LED; fixed output |

These are arbitrary application choices for the example. BCM 17 does not imply Arduino D17, and BOARD 11 does not imply Arduino D11. BOARD 11 first translates to BCM 17, whose mapping is switch; only the resource name crosses the wire.

The mapping must identify a known application name and version, and match both names and declared capabilities. Read-only inputs and write-only outputs are valid resources. A fixed resource does not need to permit MODE in order to be bound by GPIO.setup.

### Create the configuration

Save this file as `minimal.toml`, replacing the port with the actual serial device:

```toml
[connection]
port = "/dev/ttyUSB0"
baudrate = 115200

[device]
app = "Minimal"
appver = "1.0.0"

[gpio.bcm_to_resource."17"]
name = "switch"
kind = "fixed-input"
pull = "up"
cleanup = "local-only"

[gpio.bcm_to_resource."18"]
name = "led"
kind = "fixed-output"
cleanup = "local-only"
```

The same configuration is provided in the [paired example](https://github.com/topquark22/PyPinBridge/blob/main/examples/pi_gpio/minimal.toml). Both mapping keys use BCM numbers even when the program selects BOARD mode.

The fixed-input mapping says the sketch has already configured the input appropriately. Fixed-output declares that the sketch has configured its output. A configurable entry instead requires the resource to advertise MODE plus the appropriate digital operation; the user supplies pull selection at setup. The facade validates the declared capabilities but cannot independently establish the actual electrical state or wiring.

See [Configuration]({{ '/manual/configuration/' | relative_url }}) for the complete field rules, programmatic MappingEntry configuration and precedence.

## Run a first compatibility program

The following program blinks the built-in LED on the Nano and reads the logic level of the switch once. It uses the Minimal mapping above.

```python
from time import sleep
import pypinbridge.GPIO as GPIO

GPIO.configure(config="minimal.toml")
GPIO.setmode(GPIO.BCM)

try:
    GPIO.setup(17, GPIO.IN, pull_up_down=GPIO.PUD_UP)
    GPIO.setup(18, GPIO.OUT, initial=GPIO.LOW)
    print("Switch logic level:", GPIO.input(17))
    for _ in range(3):
        GPIO.output(18, GPIO.HIGH)
        sleep(0.5)
        GPIO.output(18, GPIO.LOW)
        sleep(0.5)
    GPIO.cleanup()
finally:
    GPIO.close()
```

The first setup connects and validates the configured sketch plus mapping. setup on the fixed input checks the specified direction and pull policy without sending MODE. setup on the fixed LED establishes the local binding, then sends WRITE for the explicit initial value; it does not remotely change its pin mode.

Expect three visible blinks on the actual Nano's L LED, not the Raspberry Pi or the Nano serial activity LEDs. A normal completion writes LOW before local cleanup. Error or disconnect does not guarantee that the last level was restored.

### Use BOARD numbering instead

After full cleanup or close, the same resource mapping can be addressed through BOARD numbering:

```python
import pypinbridge.GPIO as GPIO

GPIO.configure(config="minimal.toml")
GPIO.setmode(GPIO.BOARD)
try:
    GPIO.setup(11, GPIO.IN, pull_up_down=GPIO.PUD_UP)
    GPIO.setup(12, GPIO.OUT, initial=GPIO.LOW)
    print(GPIO.input(11))
    GPIO.output(12, GPIO.HIGH)
    GPIO.output(12, GPIO.LOW)
    GPIO.cleanup()
finally:
    GPIO.close()
```

No alternative GPIO mapping file is required. BOARD numbering uses the standard Raspberry Pi 40-pin header's GPIO-to-BCM convention; power and ground pins are not GPIO channels. The full translation table is in the [facade reference](https://github.com/topquark22/PyPinBridge/blob/main/docs/RPI_GPIO.md).

Only configured mappings are valid; selecting a numbering mode does not make every logical pin available.

## Migrate with an environment-selected file

To keep deployment-specific ports and channels out of the application source, export the path of the configuration file before running your existing program.

Bash:

```sh
export PYPINBRIDGE_CONFIG="$PWD/minimal.toml"
python my_application.py
```

PowerShell:

```powershell
$env:PYPINBRIDGE_CONFIG = "$PWD\minimal.toml"
python my_application.py
```

With the variable set, an explicit GPIO.configure() call is not necessary. The first setup creates/connects the configured bridge. You still must change the import and ensure that every operation uses the supported subset. Use GPIO.close() at the appropriate end of the application to close the serial connection explicitly.

GPIO.configure(client=None, **kwargs) can alternatively provide PinBridge constructor options or an existing client, not both. Close the former facade connection and clear its bindings before reconfiguring it. Configuration and setmode do not perform serial I/O.

## Setup, batches and cleanup

The core functions mirror the supported subset:

| Function | Semantics |
|---|---|
| setmode(mode), getmode() | Select/report BCM or BOARD |
| setup(channel, direction, pull_up_down=PUD_OFF, initial=None) | Bind mapped channel(s), configure only if supported |
| input(channel) | Return integer 0/1 for one bound channel with READ capability |
| output(channel, value) | Write designated level to bound output(s) |
| cleanup(channel=None) | Clear selected bindings, or all bindings and numbering mode |
| setwarnings(enabled) | Boolean preference; no effect on remote device |
| close() | Close connection and clear numbering/bindings without calling release |

The facade accepts integer channels; setup, output and selected cleanup can use a nonempty list or tuple of distinct channels. One direction and pull setting apply to a setup batch. A scalar level can be broadcast or supplied as a matching list/tuple of levels for initial/output. Because requests are serialized, earlier elements may execute before a later one fails. A PartialOperationError identifies completed channels, failed channel and cause. This is not simultaneous hardware switching.

Calling setup again with conflicting direction or pull requires cleanup first. Fixed inputs reject pull settings incompatible with the mapping; fixed outputs cannot be changed to inputs. Configurable resources invoke their MODE callback and may reject operations depending on their state.

### Cleanup is a policy, not an electrical guarantee

TOML `cleanup = "local-only"` discards the client binding without a remote change. The default Minimal mapping uses this behavior. In contrast, `cleanup = "release"` requests a registered RELEASE callback and requires that capability. The sketch determines what release actually does.

Full cleanup clears the numbering mode and is required before switching BCM/BOARD. A per-channel cleanup leaves other bindings and the selected numbering mode in place. Close clears all bindings and the selected numbering mode, but does not perform cleanup callbacks.

For a fixed LED, explicitly write LOW if that is the intended final state before closing. An actuator's safe behavior must be ensured by independent local logic; neither cleanup, disconnect nor Python process exit guarantees a safe state.

## Mix facade and native APIs without duplicating connections

If a program requires both familiar GPIO syntax and named-resource or application-specific operations, share one PinBridge instance:

```python
import pypinbridge.GPIO as GPIO
from pypinbridge import PinBridge

bridge = PinBridge(config="minimal.toml")
GPIO.configure(bridge)
GPIO.setmode(GPIO.BCM)
try:
    GPIO.setup(18, GPIO.OUT, initial=GPIO.LOW)
    bridge.gpio.write("led", 1)
    # A native mutation invalidates that facade binding.
    GPIO.setup(18, GPIO.OUT)
    GPIO.output(18, GPIO.LOW)
    GPIO.cleanup()
finally:
    GPIO.close()
```

The facade owns the shared connection's close as well. Do not instantiate another client for the same serial port. Native mutations to the corresponding resource can invalidate its facade binding; named methods and custom service callbacks can invalidate all bindings because they may affect arbitrary sketch state. Repeat required GPIO.setup after such calls, and after a recovery.

When the host sees a communication fault, stop ordinary calls. The standalone facade requires explicit close and then a new numbering/setup sequence. With a shared client, explicitly reconnect as appropriate, obtain new native handles, inspect actual application state and re-establish bindings. Do not infer physical safety from a newly established logical binding.

## Adapt a Debounce sketch

For PinBridge 1.2.1's basic_gpio example, replace the device identity by BasicGPIO 1.0.0 and the fixed input's registered name by button instead of switch. The BCM/BOARD translation and Nano D2 physical wiring can remain the same if that is your application design. Earlier released 1.1.0 and 1.2.0 basic_gpio sketches report PinBridge 1.1.0 as the default application identity. Check the actual uploaded sketch, and use the legacy identity only when that contract is known.

Do not reuse Minimal's device and resource configuration blindly. An identity and capability check protects against this kind of wrong-sketch use.

## Run supplied tests

The PyPinBridge source archive contains paired examples, the Minimal configuration and hardware tests. From its extracted root in the chosen virtual environment, with the Minimal sketch uploaded and Serial Monitor closed:

```sh
python examples/pi_gpio/pi_gpio.py examples/pi_gpio/minimal.toml
python examples/pi_gpio/pi_gpio.py examples/pi_gpio/minimal.toml --board
python tests/rpi_gpio.py --port /dev/ttyUSB0 --check-input
```

Edit the example configuration's port first. The example reads the switch once and writes that logic level to the LED; the hardware test verifies repeated blinks and prompts for interactive input changes in both numbering modes. Use a source archive matching your installed release or an explicitly selected development checkout. The documented BCM/BOARD and Pi/Nano physical acceptance applies to the recorded release, not automatic qualification of future builds. See the [validation record](https://github.com/topquark22/PinBridge/blob/main/docs/VALIDATION.md).

For specific failures, proceed to [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}).
