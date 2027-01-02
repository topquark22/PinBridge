---
title: "Reference solution: Light intensity logger"
permalink: /workbook/solutions/light-logger/
section: workbook
---

[Back to the exercise]({{ '/workbook/light-logger/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

The firmware runs a 100 ms periodic sample, averaging a fixed eight-element window. Each status reply is a coherent snapshot; sequence starts at 1 after the first sample and wraps modulo 2³². The host waits for calibration stabilization, rejects a separation below 20 counts, and creates a new timestamped CSV exclusively. This relative interpolation is intentionally not a conversion to lux.

The application identity is LightLogger 1.0.0. If the Arduino resets, its sequence also restarts; this simple recorder stops on link/session failure instead of joining recordings across resets.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>

PinBridge bridge;
uint16_t samples[8] = {};
uint16_t raw = 0, filtered = 0;
uint32_t sum = 0, seq = 0, last = 0;
uint8_t pos = 0, filled = 0;
bool ready = false;

void sampleLight() {
  raw = static_cast<uint16_t>(analogRead(A0));
  sum -= samples[pos];
  samples[pos] = raw;
  sum += raw;
  pos = (pos + 1) % 8;
  if (filled < 8) ++filled;
  filtered = static_cast<uint16_t>(sum / filled);
  ++seq;
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("raw", raw) || !reply.putUInt("filtered", filtered)
      || !reply.putUInt("seq", seq)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor method = {"lightStatus", ServiceRead};

void setup() {
  pinMode(A0, INPUT);
  sampleLight();
  last = millis();
  ready = bridge.setApplicationInfo("LightLogger", "1.0.0")
       && bridge.registerMethod(method, status)
       && bridge.begin();
}

void loop() {
  uint32_t now = millis();
  if (now - last >= 100) {
    last = now;
    sampleLight();
  }
  if (ready) bridge.update();
}
```

## Python program

Save this as `light_logger.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
import csv
from datetime import datetime, timezone
from time import monotonic, sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"


def relative(value, dark, bright):
    return max(0.0, min(100.0, 100 * (value - dark) / (bright - dark)))


with PinBridge(port=PORT, expected_app="LightLogger",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    input("Shade the LDR, maintain the shade, press Enter: ")
    sleep(1)
    dark = rpc.lightStatus()["filtered"]
    input("Illuminate the LDR, maintain the light, press Enter: ")
    sleep(1)
    bright = rpc.lightStatus()["filtered"]
    if bright - dark < 20:
        raise ValueError("Calibration needs at least 20 increasing counts")
    print("Dark / bright references:", dark, bright)

    name = datetime.now(timezone.utc).strftime("light-%Y%m%dT%H%M%S%fZ.csv")
    end = monotonic() + 30
    previous = None
    with open(name, "x", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(("utc", "seq", "raw", "filtered", "relative_pct"))
        try:
            while monotonic() < end:
                row = rpc.lightStatus()
                if row["seq"] != previous:
                    value = relative(row["filtered"], dark, bright)
                    writer.writerow((datetime.now(timezone.utc).isoformat(),
                                     row["seq"], row["raw"], row["filtered"],
                                     f"{value:.1f}"))
                    print(f"{value:5.1f}% " + "#" * int(value / 5))
                    previous = row["seq"]
                sleep(0.25)
        except KeyboardInterrupt:
            pass
    print("Saved", name)
```

```sh
python light_logger.py
```

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
