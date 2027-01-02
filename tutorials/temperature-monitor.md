---
title: "11. Remote temperature monitor"
permalink: /tutorials/temperature-monitor/
section: tutorials
---

This capstone combines local sampling, remote configuration, a physical alarm and an ongoing host display. It is a small independent temperature monitor in the spirit of [Thermon](https://github.com/topquark22/Thermon). It does not require the Thermon firmware or a radio module.

## Objectives and equipment

Use a classic Nano, USB cable, breadboard, jumpers and a TMP36 analog temperature sensor with a verified pinout. The built-in L LED serves as the alarm indicator.

Disconnect USB power before wiring. Identify the supply, output and ground pins from the datasheet for your exact TMP36 package; do not infer the physical order from the names in this table.

| TMP36 terminal | Nano |
|---|---|
| Supply | 5V |
| Analog output | A0 |
| Ground | GND |

Use only the Nano's regulated supply for this bench circuit. Check the sensor's orientation before applying power. Do not connect this project to heaters, mains-powered equipment or a safety-critical alarm. It is an approximate ambient-temperature demonstration, not calibrated instrumentation.

The TMP36 has a nominal 500 mV offset at 0 °C and a 10 mV/°C scale. With the Nano's default analog reference near 5 V, the sketch estimates temperature in tenths of a degree Celsius. One ten-bit ADC count at 5 V corresponds to approximately 0.49 °C. The supply/reference voltage and sensor tolerances affect accuracy.

The controller samples every 250 ms and applies a 2 °C hysteresis to a high-temperature alarm. It retains local control if the host goes away.

| Method | Operation | Input | Result |
|---|---|---|---|
| setLimit | WRITE | limit_dc: integer 100–500 | None |
| status | READ | None | temp_dc, limit_dc, alarm, raw |

The default limit is 300 (30 °C). The alarm turns on at or above the limit and off at or below the limit minus 20 (2 °C). A valid limit change applies at the next local sample.

## Arduino sketch

Create the sketch `temperature_monitor` with the following complete contents. Verify and upload it to the Nano, then close Serial Monitor.

```cpp
#include <PinBridge.h>

constexpr uint8_t SENSOR_PIN = A0;
constexpr uint32_t SAMPLE_MS = 250;
constexpr int16_t HYSTERESIS_DC = 20;
// Nominal ADC reference; replace with a measured value if calibrated.
constexpr int32_t REF_MV = 5000;

PinBridge bridge;
uint16_t rawCount = 0;
int16_t tempDc = 0;
int16_t limitDc = 300;
bool alarm = false;
uint32_t lastSample = 0;
bool ready = false;

void sampleTemperature() {
  rawCount = static_cast<uint16_t>(analogRead(SENSOR_PIN));
  int32_t mv = (static_cast<int32_t>(rawCount) * REF_MV + 512) / 1024;
  // 10 mV/degree C; millivolts above the 500 mV offset
  // are numerically equal to tenths of a degree C.
  tempDc = static_cast<int16_t>(mv - 500);

  if (!alarm && tempDc >= limitDc) {
    alarm = true;
  } else if (alarm && tempDc <= limitDc - HYSTERESIS_DC) {
    alarm = false;
  }
  digitalWrite(LED_BUILTIN, alarm ? HIGH : LOW);
}

ServiceStatus setLimit(const ServiceRequest& request,
                       ServiceReply&, void*) {
  int64_t value;
  if (request.fieldCount() != 1 || !request.getInt("limit_dc", value)
      || value < 100 || value > 500) {
    return ServiceStatus::serviceError(256);
  }
  limitDc = static_cast<int16_t>(value);
  return ServiceStatus::ok();
}

ServiceStatus readStatus(const ServiceRequest& request,
                         ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putInt("temp_dc", tempDc)
      || !reply.putInt("limit_dc", limitDc)
      || !reply.putBool("alarm", alarm)
      || !reply.putUInt("raw", rawCount)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor limitMethod = {"setLimit", ServiceWrite};
static const MethodDescriptor statusMethod = {"status", ServiceRead};

void setup() {
  pinMode(SENSOR_PIN, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  sampleTemperature();
  lastSample = millis();
  ready = bridge.setApplicationInfo("TemperatureDemo", "1.0.0")
       && bridge.registerMethod(limitMethod, setLimit)
       && bridge.registerMethod(statusMethod, readStatus)
       && bridge.begin();
}

void loop() {
  uint32_t now = millis();
  if (now - lastSample >= SAMPLE_MS) {
    lastSample = now;
    sampleTemperature();
  }
  if (ready) {
    bridge.update();
  }
}
```

## Python program

Save this as `temperature_monitor.py`, set `PORT` to the actual serial port, and run it using your installed Python environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"
LIMIT_DC = 280  # 28.0 degrees Celsius

with PinBridge(port=PORT, expected_app="TemperatureDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    rpc.setLimit(limit_dc=LIMIT_DC)
    try:
        while True:
            status = rpc.status()
            print(f"T={status['temp_dc'] / 10:5.1f} C  "
                  f"limit={status['limit_dc'] / 10:4.1f} C  "
                  f"ADC={status['raw']:4d}  "
                  f"alarm={'ON' if status['alarm'] else 'off'}")
            sleep(0.5)
    except KeyboardInterrupt:
        pass

print("Host disconnected; local sampling and alarm continue.")
```

```sh
python temperature_monitor.py
```

## Observe the result

A sensor near room temperature should report a plausible value. At approximately 25 °C the nominal sensor output is 750 mV, corresponding to about 154 ADC counts using the assumed reference. Actual readings depend on the hardware; do not expect tenth-degree accuracy just because the display has one decimal place.

Warm the sensor gently with your fingers; if the limit is crossed the LED lights and alarm becomes ON. Allow it to cool naturally. The LED goes out after the reading falls to 2 °C below the configured limit. If the ambient temperature makes this difficult, adjust LIMIT_DC to a suitable value within the permitted range and rerun. Do not use a flame or a hot element.

Stop the Python program and continue to observe the LED while the Nano has uninterrupted power. Local sampling and alarm evaluation continue without host requests. If the board itself resets, the default limit and initial alarm state are restored.

## How it works

Like the autonomous blink project, the loop performs a periodic task without delay(). The ADC conversion and integer scaling occur locally. The host receives normalized application quantities, including the raw count for diagnosis, in a single small status reply. Scaling temperature to tenths of degrees avoids depending on floating-point CBOR support.

Hysteresis introduces a distinct clearing threshold so small changes near the activation limit do not immediately reverse the alarm state. The setter validates the complete request and updates the local configuration. Status returns a snapshot; immediately after setting a limit, the alarm may still reflect the preceding sample.

The application defines its own semantics. A USB connection failure does not directly turn off the alarm. This teaching sketch has no sensor disconnect diagnostics, independent watchdog, persistent settings or qualified safety behavior; a disconnected sensor can report an erroneous value. It is not a protective device.

## Experiments

- Log the status dictionary to a CSV file with a host timestamp.
- Add a getter for the latest minimum and maximum temperatures since startup.
- Introduce a validated configurable hysteresis method, documenting units and bounds.
- Apply the recovery pattern from [Tutorial 10]({{ '/tutorials/session-recovery/' | relative_url }}) to the status monitor; read the actual limit after reconnect rather than automatically replaying a failed write.
- Explore Thermon for an independent, more advanced temperature monitoring project with a digital thermocouple interface, optional display and remote radio link.

The key architectural lesson is that the Arduino owns its measurement and alarm logic. PinBridge provides a deliberate remote interface for inspection and configuration.
