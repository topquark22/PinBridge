---
title: "Reference solution: Environmental monitoring station"
permalink: /workbook/solutions/environment-station/
section: workbook
---

[Back to the exercise]({{ '/workbook/environment-station/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

The Nano reads both channels once per interval and applies two independent hysteresis latches. The approximate TMP36 conversion uses a nominal ADC reference of 5000 mV; one count is around 0.49 °C. The host records new snapshots and reports excessive sample age rather than logging it. Analog open-circuit diagnostics are not implemented.

The application identity is EnvironmentDemo 1.0.0. Configure all three settings in a single write and read them back separately via settings. The host settings arguments are optional as a group; if omitted the program only observes.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>

PinBridge bridge;
uint32_t intervalMs = 500, sampledAt = 0, seq = 0;
int16_t limitDc = 300, tempDc = 0;
uint16_t darkLimit = 300, light = 0;
bool hot = false, dark = false, ready = false;

void sample() {
  int32_t mv = (static_cast<int32_t>(analogRead(A0)) * 5000 + 512) / 1024;
  tempDc = static_cast<int16_t>(mv - 500);
  light = static_cast<uint16_t>(analogRead(A1));
  if (!hot && tempDc >= limitDc) hot = true;
  else if (hot && tempDc <= limitDc - 20) hot = false;
  if (!dark && light <= darkLimit) dark = true;
  else if (dark && light >= darkLimit + 20) dark = false;
  digitalWrite(3, hot ? HIGH : LOW);
  digitalWrite(4, dark ? HIGH : LOW);
  sampledAt = millis();
  ++seq;
}

ServiceStatus configure(const ServiceRequest& request,
                        ServiceReply&, void*) {
  uint64_t ms, threshold;
  int64_t limit;
  if (request.fieldCount() != 3 || !request.getUInt("ms", ms)
      || !request.getInt("limit_dc", limit)
      || !request.getUInt("dark", threshold)
      || ms < 250 || ms > 5000 || limit < 100 || limit > 500
      || threshold > 1003) {
    return ServiceStatus::serviceError(256);
  }
  intervalMs = static_cast<uint32_t>(ms);
  limitDc = static_cast<int16_t>(limit);
  darkLimit = static_cast<uint16_t>(threshold);
  return ServiceStatus::ok();
}

ServiceStatus settings(const ServiceRequest& request,
                       ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("ms", intervalMs) || !reply.putInt("limit_dc", limitDc)
      || !reply.putUInt("dark", darkLimit)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("seq", seq) || !reply.putInt("temp_dc", tempDc)
      || !reply.putUInt("light", light) || !reply.putBool("hot", hot)
      || !reply.putBool("dark", dark)
      || !reply.putUInt("age_ms", millis() - sampledAt)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor configMethod = {"configure", ServiceWrite};
static const MethodDescriptor settingsMethod = {"settings", ServiceRead};
static const MethodDescriptor statusMethod = {"envStatus", ServiceRead};

void setup() {
  pinMode(A0, INPUT);
  pinMode(A1, INPUT);
  pinMode(3, OUTPUT);
  pinMode(4, OUTPUT);
  sample();
  ready = bridge.setApplicationInfo("EnvironmentDemo", "1.0.0")
       && bridge.registerMethod(configMethod, configure)
       && bridge.registerMethod(settingsMethod, settings)
       && bridge.registerMethod(statusMethod, status)
       && bridge.begin();
}

void loop() {
  if (millis() - sampledAt >= intervalMs) sample();
  if (ready) bridge.update();
}
```

## Python program

Save this as `environment_station.py`. Set PORT to your actual Nano serial port and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
import argparse
import csv
from datetime import datetime, timezone
from time import sleep
from pypinbridge import PinBridge

PORT = "/dev/ttyUSB0"
parser = argparse.ArgumentParser()
parser.add_argument("--interval", type=int)
parser.add_argument("--limit-dc", type=int)
parser.add_argument("--dark", type=int)
args = parser.parse_args()
values = (args.interval, args.limit_dc, args.dark)
if any(v is not None for v in values) and any(v is None for v in values):
    parser.error("specify all three configuration values or none")

name = datetime.now(timezone.utc).strftime("env-%Y%m%dT%H%M%S%fZ.csv")
with PinBridge(port=PORT, expected_app="EnvironmentDemo",
               expected_appver="1.0.0") as bridge:
    rpc = bridge.rpc
    if args.interval is not None:
        rpc.configure(ms=args.interval, limit_dc=args.limit_dc, dark=args.dark)
    config = rpc.settings()
    print("Configuration:", config)
    previous = None
    with open(name, "x", newline="", encoding="utf-8") as file:
        writer = csv.writer(file)
        writer.writerow(("utc", "seq", "temp_c", "light", "hot", "dark"))
        try:
            while True:
                s = rpc.envStatus()
                if s["age_ms"] > config["ms"] + 1000:
                    print("Stale sample:", s["age_ms"], "ms")
                elif s["seq"] != previous:
                    if previous is not None:
                        delta = (s["seq"] - previous) % (2 ** 32)
                        if delta > 1:
                            print("Skipped samples:", delta - 1)
                    writer.writerow((datetime.now(timezone.utc).isoformat(),
                                     s["seq"], s["temp_dc"] / 10,
                                     s["light"], s["hot"], s["dark"]))
                    print(s)
                    previous = s["seq"]
                sleep(0.25)
        except KeyboardInterrupt:
            pass
```

```sh
python environment_station.py
```

To configure all three settings, for example, use python environment_station.py --interval 1000 --limit-dc 280 --dark 300. Press Ctrl+C to stop recording; closing serial does not change the local alarm policy.

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
