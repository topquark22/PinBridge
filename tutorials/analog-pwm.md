---
title: "5. Potentiometer and PWM"
permalink: /tutorials/analog-pwm/
section: tutorials
---

A potentiometer produces a continuously varying voltage. In this project Python polls an analog resource, scales the value and sends it back as an analog-output command. The Nano produces the PWM waveform locally.

## Objectives and equipment

Use a classic Nano, USB cable, 10 kΩ linear potentiometer, ordinary LED, 330 Ω resistor, breadboard and jumper wires. Disconnect USB power while wiring.

| From | To |
|---|---|
| Potentiometer outer terminal | Nano 5V |
| Other outer terminal | Nano GND |
| Potentiometer wiper (centre terminal on typical pots) | Nano A0 |
| Nano D3 | 330 Ω resistor |
| Other resistor lead | LED anode (usually longer lead) |
| LED cathode | Nano GND |

D3 is a PWM-capable digital pin on the reference Nano. Do not connect an LED directly to an output without its resistor, or apply an external voltage to A0 in this circuit. Reconnect USB only after checking the wiring.

The sketch exposes `pot` as a normalized analog input (0–1023) and `led` as a normalized analog output (0–255).

## Arduino sketch

Create the sketch `analog_pwm` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
#include <PinBridge.h>

const uint8_t POT_PIN = A0;
const uint8_t LED_PIN = 3;  // PWM-capable pin on the classic Nano
PinBridge bridge;
bool ready = false;

ResourceStatus readPot(void*, uint16_t& value) {
  value = static_cast<uint16_t>(analogRead(POT_PIN));
  return ResourceStatus::Ok;
}

ResourceStatus writeBrightness(void*, uint8_t duty) {
  analogWrite(LED_PIN, duty);
  return ResourceStatus::Ok;
}

static const ResourceDescriptor potResource =
  ResourceBuilder("pot").analogRead(readPot).build();

static const ResourceDescriptor ledResource =
  ResourceBuilder("led").analogWrite(writeBrightness).build();

void setup() {
  pinMode(POT_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  analogWrite(LED_PIN, 0);

  ready = bridge.setApplicationInfo("AnalogGPIO", "1.0.0")
       && bridge.registerResource(potResource)
       && bridge.registerResource(ledResource)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

## Python program

Save this as `analog_pwm.py`, set `PORT` to your Nano's port (for example `"COM6"`), and run it in the virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"

with PinBridge(port=PORT, expected_app="AnalogGPIO",
               expected_appver="1.0.0") as bridge:
    gpio = bridge.gpio
    try:
        while True:
            count = gpio.analog_read("pot")
            duty = count * 255 // 1023
            gpio.pwm("led", duty)
            print(f"ADC={count:4d} PWM={duty:3d}")
            sleep(0.1)
    except KeyboardInterrupt:
        gpio.pwm("led", 0)
```

```sh
python analog_pwm.py
```

## Observe the result

Turn the potentiometer from one extreme to the other. ADC should span approximately 0–1023 and PWM approximately 0–255. The external LED goes from dark to bright. At the middle you should see roughly 512 and 127 respectively; the apparent brightness is not necessarily half.

Stop with Ctrl+C while connected to turn the LED off. If the serial link has failed, the last duty may remain set until a reset or a new write.

## How it works

The two descriptors declare different capabilities and neither needs remote mode configuration. The input callback calls Arduino analogRead; the output callback calls analogWrite. The integer expression maps the ten-bit normalized input into an eight-bit duty command without overflow in Python.

On the classic Nano, analogWrite is PWM, not a true analog voltage: the local hardware generates a repetitive high/low waveform. The host sets duty cycle but does not schedule pulse edges. Other providers may implement analog output with a DAC or a virtual quantity.

## Experiments

- Reverse the response using 255 minus duty.
- Compare raw readings at fixed positions and inspect their variation over time.
- Try a nonlinear mapping, for example duty = count * count * 255 // (1023 * 1023).
- Change only the sketch's pin assignment to another suitable PWM pin (and move the wire). Leave the host unchanged.

See [Named GPIO resources]({{ '/manual/gpio/' | relative_url }}).
