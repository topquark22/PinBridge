# Named GPIO resources

[Documentation index](README.md)

PinBridge never calls Arduino pinMode(), digitalRead(), digitalWrite(),
analogRead() or analogWrite() to access GPIO on its own. Your sketch
or its peripheral library owns the hardware. It registers named
resources and supplies callbacks for the operations it chooses to
expose. A resource may be a physical pin, a debounced input, a cached
sensor reading, an output controller or a virtual signal.

The host uses the name and advertised capabilities, never an Arduino
pin number. Register only resources intentionally exposed to the host.

## ResourceDescriptor

From [PinBridgeResources.h](../src/PinBridgeResources.h):

```cpp
struct ResourceDescriptor {
  const char* name;
  uint8_t modes;
  ResourceStatus (*configure)(void* context, ResourceMode mode, bool initial);
  ResourceStatus (*read)(void* context, bool& value);
  ResourceStatus (*write)(void* context, bool value);
  ResourceStatus (*analog)(void* context, uint16_t& value);
  ResourceStatus (*pwm)(void* context, uint8_t duty);
  ResourceStatus (*release)(void* context);
};
```

Names are case-sensitive ASCII strings of 1–24 characters. The first
character must be A–Z, a–z or 0–9; subsequent characters may also be
underscore, period or hyphen. Resource names must be unique within
the GPIO registry. They need not resemble hardware labels.

Register a static descriptor with registerResource(descriptor, context)
before begin(). The descriptor, its name and any non-null context must
remain valid, as described in the [API reference](API.md). Registration
does not call the provider. The default capacity is eight resources.

A null callback means the corresponding operation is unsupported.
At least one operation or configuration mode must be present. Set modes
to zero if configure is null; otherwise at least one supported mode
must be declared and no undefined mode bits may be set.

## ResourceBuilder

ResourceBuilder is an optional C++11 helper for constructing a descriptor
without remembering the positional order of its callbacks:

```cpp
static const ResourceDescriptor led =
  ResourceBuilder("led").write(writeLed).build();
```

This is equivalent to the existing aggregate initialization:

```cpp
static const ResourceDescriptor led = {
  "led", 0, nullptr, nullptr, writeLed, nullptr, nullptr, nullptr
};
```

Use any of the following chainable operations in any order:

| Operation | Descriptor field set |
|---|---|
| `configure(modes, callback)` | Supported mode mask and configure callback |
| `read(callback)` | Digital read |
| `write(callback)` | Digital write |
| `analogRead(callback)` | Analog read (sets `analog`) |
| `analogWrite(callback)` | Analog output (sets `pwm`) |
| `release(callback)` | Explicit release |
| `build()` | Return a ResourceDescriptor by value |

The builder's `analogRead(callback)` and `analogWrite(callback)` methods
set the existing descriptor fields `analog` and `pwm`, respectively.
The ANALOG and PWM wire operations retain their original names.

All callbacks are initially null and the mode mask is zero. Each
operation returns a new builder with that field replaced; the original
builder is unchanged. Repeating an operation replaces its previous
callback. Pass the same callback signatures as for ResourceDescriptor.
The normal registration checks, including the mode mask and supported
capabilities, still apply.

The builder is constexpr in C++11 and can be evaluated at compile time
when supplied constant-expression arguments, such as ordinary function
pointers. Captureless lambdas can also be used; constant evaluation of
their conversion to function pointers depends on the C++ standard.
There is no allocation or change to the descriptor's layout.

**Lifetime:** Store the completed descriptor in a static or otherwise
sufficiently long-lived object before registering it. Do not pass
`ResourceBuilder("led").write(writeLed).build()` directly to
`registerResource()`, which borrows the descriptor rather than copying
it. Its name and any registered context must also remain valid.

Existing positional initializers are fully supported. Neither the wire
protocol nor the Python API changes.

## Mode enum and mask

ResourceMode is a numeric mode passed to configure(). The modes field
is a bit mask of the permitted modes, not a mode value.

| ResourceMode | Wire value | ResourceModeMask constant | Mask value |
|---|---:|---|---:|
| Input | 0 | ResourceModeInput | 1 |
| InputPullUp | 1 | ResourceModeInputPullUp | 2 |
| Output | 2 | ResourceModeOutput | 4 |

For example, ResourceModeInput | ResourceModeInputPullUp allows either
input mode. Do not pass Arduino INPUT/INPUT_PULLUP/OUTPUT constants as
wire mode values; the provider translates to its own hardware API.

## Callback reference

All operations return ResourceStatus. Output references are meaningful
only on an Ok result; assign them before returning Ok.

| Callback | Contract |
|---|---|
| configure(context, mode, initial) | Apply the declared mode. For Output, select the initial level; if omitted by the host the current implementation passes false. For input modes ignore initial. |
| read(context, value) | Set the current Boolean logic value. Wire result is integer 0 or 1, not a CBOR Boolean. |
| write(context, value) | Set the output logic value. Wire argument is integer 0 or 1, converted to bool. |
| analog(context, value) | Set a normalized unsigned analogue input value from 0 through 1023. |
| pwm(context, duty) | Apply a normalized unsigned analogue output value from 0 through 255. |
| release(context) | Perform the provider's documented release action. |

MODE accepts an optional initial value only for Output. The wire
dispatcher validates the request shape, mode, numerical range and
declared capability before calling the provider. It does not maintain
the current mode or infer that a successful configure is a prerequisite
for every provider. The provider keeps any state and checks it before
side effects. The analogue result is checked against 0–1023; an
out-of-range result produces FAILED.

The `pwm` field is the historical name of the analogue-output callback;
it does not require the provider to generate PWM. The sketch may use
a PWM output, a DAC, a peripheral or an entirely virtual value.
The provider chooses the scaling, resolution and hardware meaning.
This is not a frequency, timer or voltage control API. An analogue-input
provider similarly defines the conversion from its own signal to
the normalized wire range.

## ResourceStatus

| Value | Code | Meaning |
|---|---:|---|
| Ok | 0 | Operation completed |
| Unsupported | 3 | Operation not supported by provider |
| BadMode | 4 | Invalid or rejected mode |
| BadValue | 5 | Invalid argument for the resource |
| NotConfigured | 6 | Provider requires prior configuration |
| WrongMode | 7 | Operation incompatible with current provider mode |
| Failed | 8 | Provider operation failed |
| Busy | 9 | Provider is temporarily unable to perform the operation |

Non-Ok statuses become group 64 errors. Unknown callback status values
map to Failed. The dispatcher itself reports unknown names/indexes as
BAD_RESOURCE (1). See [Errors](ERRORS.md).

## Discovery capability bits

The dispatcher derives capabilities from the descriptor; you do not
supply a separate capability byte. The client receives this bit mask
as caps in resource discovery:

| Bit value | Operation |
|---:|---|
| 1 | Digital read |
| 2 | Digital write |
| 4 | Analogue read |
| 8 | Analogue output (PWM wire capability) |
| 16 | Configure input |
| 32 | Configure input with pull-up |
| 64 | Configure output |
| 128 | Release |

The catalogue is enumerated in registration order and advertises
supported operations, not current electrical state. A resource can
support multiple operations on the same hardware but reject an operation
in the wrong mode.

## Fixed-function resources

For hardware that is already initialized by the sketch, omit configure
and modes. This is the simplest and usually the safest interface.
For example, an onboard LED can be write-only:

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

ResourceStatus writeLed(void*, bool value) {
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor led =
  ResourceBuilder("led").write(writeLed).build();

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  ready = bridge.registerResource(led) && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

Here the host can write led without MODE, but cannot read it, change its
mode or release it. PinBridge does not implicitly expose other pins.

For a processed input, return the output of the sketch's own algorithm.
The [basic_gpio example](../examples/basic_gpio/basic_gpio.ino) samples
a GPIOUtils Debounce object in loop() and returns its stable value in the
read callback. A provider can also return the result of filtering,
calibration or a peripheral-specific library without exposing a pin.

## Configurable resources

If a host must configure a resource, implement a provider state machine.
The [configurable_gpio example](../examples/configurable_gpio/configurable_gpio.ino)
demonstrates all three modes, digital read and write, and explicit release.
The following illustrative sketch exposes the built-in LED as an
output-only configurable resource. It keeps the LED under sketch
control and demonstrates explicit configuration and release.

```cpp
#include <PinBridge.h>

struct LedState {
  bool configured;
};

PinBridge bridge;
LedState state = {false};
bool ready = false;

ResourceStatus configureLed(void* context, ResourceMode mode, bool initial) {
  LedState& led = *static_cast<LedState*>(context);
  if (mode != ResourceMode::Output) {
    return ResourceStatus::BadMode;
  }
  digitalWrite(LED_BUILTIN, initial ? HIGH : LOW);
  pinMode(LED_BUILTIN, OUTPUT);
  led.configured = true;
  return ResourceStatus::Ok;
}

ResourceStatus writeLed(void* context, bool value) {
  LedState& led = *static_cast<LedState*>(context);
  if (!led.configured) {
    return ResourceStatus::NotConfigured;
  }
  digitalWrite(LED_BUILTIN, value ? HIGH : LOW);
  return ResourceStatus::Ok;
}

ResourceStatus releaseLed(void* context) {
  LedState& led = *static_cast<LedState*>(context);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(LED_BUILTIN, INPUT);
  led.configured = false;
  return ResourceStatus::Ok;
}

static const ResourceDescriptor led =
  ResourceBuilder("out")
    .configure(ResourceModeOutput, configureLed)
    .write(writeLed)
    .release(releaseLed)
    .build();

void setup() {
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(LED_BUILTIN, INPUT);
  ready = bridge.setApplicationInfo("ConfigurableLED", "1.0.0")
       && bridge.registerResource(led, &state)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

A compatible client can configure out, write it, then explicitly release
it. For example, when this sketch (not Minimal) is running:

```python
from pypinbridge import PinBridge, Mode

with PinBridge(port="COM3", expected_app="ConfigurableLED",
               expected_appver="1.0.0") as bridge:
    bridge.gpio.setup("out", Mode.OUTPUT, initial=0)
    bridge.gpio.write("out", 1)
    bridge.gpio.release("out")
```

The release policy in this example turns the LED off and makes the
pin an input. This is not a universal safe-state policy; select the
appropriate electrical and application behavior for your hardware.

## Ownership and disconnects

A session establishment, host close, or PinBridge end() does not call
configure, release or any other provider. Losing a host connection
is not guaranteed to reset the Nano or turn off outputs. If your
application requires a communication-loss watchdog, an interlock or
a maximum output-on interval, implement that policy locally in the
sketch. It remains active even if communication is unavailable.

Do not rely on the remote client or a reply as the sole mechanism
for controlling hazardous hardware. A lost response can follow an
already executed callback. See [Errors and recovery](ERRORS.md).
