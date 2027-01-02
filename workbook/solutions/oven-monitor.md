---
title: "Reference solution: Oven temperature monitor and range alert"
permalink: /workbook/solutions/oven-monitor/
section: workbook
---

[Back to the exercise]({{ '/workbook/oven-monitor/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

The reference uses the same integer MAX31855Lite acquisition interface as Thermon, but implements a standalone local oven-mode state machine. This avoids requiring Thermon's optional RF24/LCD build dependencies. To extend Thermon itself, keep its acquisition, history and alarm output modules, add an armed/preheat/monitoring state locally before applying its range alarm, and expose that state through an explicit versioned application interface. Do not claim the unmodified Thermon RPC contract already implements this workflow.

The five phase values are idle=0, preheat=1, in-range=2, low=3 and high=4. Invalid measurement quality is a separate flag, not a phase. On sensor fault or stale data the range and ready indicators turn off, the fault indicator is lit, and the previous phase is retained. After a valid sample, the phase is reevaluated. Idle also reports measurement faults, but cannot raise a ready/range indication.

Configuration accepts temperatures from 0 to 300 °C, lower ≤ target ≤ upper, and hysteresis 0.25–50 °C with twice the hysteresis no greater than the total band. Arming is allowed only in idle, immediately clears history, and starts evaluating on the next valid sample. Disarm freezes min/max until the next arm; the fault indicator still reflects sensor validity. The firmware has a 1.5 s freshness budget (time since last good read) and samples at 250 ms in hardware mode. The deliberate simulation variant uses 1 s intervals and accelerates an otherwise lengthy oven cycle; it ignores the converter, so do not mistake its data for real temperature.

Using the optional compile-time OVEN_SIMULATION definition, feed a fixed trace from the synthetic test table beginning when arm is called. The trace uses the O02–O09 values plus both direct jumps, an open-probe report and two missed acquisitions. When the trace finishes, it holds the final valid value. In hardware mode the driver only reports its supported converter fault mask; it neither guarantees module presence nor detects all conceivable sensor failures.

The app identity is OvenDemo 1.0.0, or OvenSimDemo 1.0.0 in simulation, so the client must explicitly select simulation before it can connect to it. This is independent of Thermon 1.0.0.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>

// Uncomment for a synthetic bench test only; no sensor is read.
// #define OVEN_SIMULATION

#ifndef OVEN_SIMULATION
#include <MAX31855Lite.h>
MAX31855Lite probe(7, 8, 12);
constexpr uint32_t SAMPLE_MS = 250;
constexpr char APP[] = "OvenDemo";
#else
constexpr uint32_t SAMPLE_MS = 1000;
constexpr char APP[] = "OvenSimDemo";
constexpr int32_t OPEN_PROBE = -99999, NO_SAMPLE = -99998;
static const int32_t trace[] = {
  2500, 17475, 17500, 16475, 16600, 16700,
  19025, 18900, 18800, 16475, 19025, 16475, 17500,
  OPEN_PROBE, 17500, NO_SAMPLE, NO_SAMPLE, 17500
};
uint8_t traceIndex = 0;
#endif

constexpr uint32_t FRESH_MS = 1500;
constexpr uint8_t RANGE_LED = 3, FAULT_LED = 4;
PinBridge bridge;
enum Phase : uint8_t { Idle, Preheat, InRange, Low, High };
Phase phase = Idle;
int32_t target = 17500, lower = 16500, upper = 19000, hysteresis = 200;
int32_t temperature = 0, minTemp = 0, maxTemp = 0;
uint32_t lastAttempt = 0, lastGood = 0;
uint8_t faults = 0;
bool haveGood = false, history = false, ready = false;

bool valid(uint32_t now) {
  return haveGood && faults == 0 && now - lastGood <= FRESH_MS;
}

void evaluate() {
  if (phase == Idle) return;
  if (phase == Preheat) {
    if (temperature < target) return;
    phase = InRange;
  }
  if (temperature < lower) phase = Low;
  else if (temperature > upper) phase = High;
  else if (phase == Low && temperature < lower + hysteresis) return;
  else if (phase == High && temperature > upper - hysteresis) return;
  else phase = InRange;
}

void sample(uint32_t now) {
  lastAttempt = now;
#ifdef OVEN_SIMULATION
  int32_t next = 2500;
  if (phase != Idle) {
    next = trace[traceIndex];
    if (traceIndex + 1 < sizeof(trace) / sizeof(trace[0])) ++traceIndex;
  }
  if (next == NO_SAMPLE) return;
  faults = next == OPEN_PROBE ? 1 : 0;
  if (faults) return;
  temperature = next;
#else
  int16_t quarters;
  faults = probe.readQuarterDegrees(quarters);
  if (faults) return;
  temperature = static_cast<int32_t>(quarters) * 25L;
#endif
  haveGood = true;
  lastGood = now;
  if (phase != Idle) {
    if (!history) {
      minTemp = maxTemp = temperature;
      history = true;
    } else {
      if (temperature < minTemp) minTemp = temperature;
      if (temperature > maxTemp) maxTemp = temperature;
    }
    evaluate();
  }
}

void indicate(uint32_t now) {
  bool ok = valid(now);
  digitalWrite(FAULT_LED, ok ? LOW : HIGH);
  digitalWrite(RANGE_LED, ok && (phase == Low || phase == High) ? HIGH : LOW);
  digitalWrite(LED_BUILTIN, ok && phase >= InRange ? HIGH : LOW);
}

ServiceStatus arm(const ServiceRequest& request, ServiceReply&, void*) {
  int64_t t, lo, hi, h;
  if (request.fieldCount() != 4 || !request.getInt("target", t)
      || !request.getInt("lower", lo) || !request.getInt("upper", hi)
      || !request.getInt("hyst", h) || phase != Idle
      || lo < 0 || hi > 30000 || lo > t || t > hi
      || h < 25 || h > 5000 || 2 * h > hi - lo) {
    return ServiceStatus::serviceError(256);
  }
  target = static_cast<int32_t>(t);
  lower = static_cast<int32_t>(lo);
  upper = static_cast<int32_t>(hi);
  hysteresis = static_cast<int32_t>(h);
  history = false;
  phase = Preheat;
#ifdef OVEN_SIMULATION
  traceIndex = 0;
#endif
  indicate(millis());
  return ServiceStatus::ok();
}

ServiceStatus disarm(const ServiceRequest& request, ServiceReply&, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  phase = Idle;
  indicate(millis());
  return ServiceStatus::ok();
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  uint32_t now = millis();
  bool ok = valid(now);
  if (!reply.putUInt("phase", phase) || !reply.putBool("valid", ok)
      || !reply.putUInt("fault", faults)
      || (haveGood && !reply.putUInt("age_ms", now - lastGood))
      || (ok && !reply.putInt("centicelsius", temperature))) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

ServiceStatus config(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putInt("target", target) || !reply.putInt("lower", lower)
      || !reply.putInt("upper", upper) || !reply.putInt("hyst", hysteresis)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

ServiceStatus getHistory(const ServiceRequest& request,
                         ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putBool("valid", history)
      || (history && (!reply.putInt("min", minTemp)
                      || !reply.putInt("max", maxTemp)))) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor armMethod = {"arm", ServiceWrite};
static const MethodDescriptor disarmMethod = {"disarm", ServiceWrite};
static const MethodDescriptor statusMethod = {"ovenStatus", ServiceRead};
static const MethodDescriptor configMethod = {"ovenConfig", ServiceRead};
static const MethodDescriptor historyMethod = {"ovenHistory", ServiceRead};

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(RANGE_LED, OUTPUT);
  pinMode(FAULT_LED, OUTPUT);
#ifndef OVEN_SIMULATION
  probe.begin();
#endif
  indicate(millis());
  lastAttempt = millis();
  ready = bridge.setApplicationInfo(APP, "1.0.0")
       && bridge.registerMethod(armMethod, arm)
       && bridge.registerMethod(disarmMethod, disarm)
       && bridge.registerMethod(statusMethod, status)
       && bridge.registerMethod(configMethod, config)
       && bridge.registerMethod(historyMethod, getHistory)
       && bridge.begin();
}

void loop() {
  uint32_t now = millis();
  if (now - lastAttempt >= SAMPLE_MS) sample(now);
  indicate(millis());
  if (ready) bridge.update();
}
```

## Python program

Save this as `oven_monitor.py` and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
import argparse
import math
from time import sleep
from pypinbridge import PinBridge, PinBridgeError

PORT = "/dev/ttyUSB0"
PHASES = ("idle", "preheating", "ready/in range", "too cold", "too hot")


def to_cc(value, fahrenheit, difference=False):
    if not math.isfinite(value):
        raise ValueError("Expected a finite temperature")
    if fahrenheit:
        value = (value if difference else value - 32) * 5 / 9
    return round(value * 100)


def display(cc, fahrenheit):
    c = cc / 100
    return f"{c * 9 / 5 + 32:.2f} F" if fahrenheit else f"{c:.2f} C"


def monitor(bridge, fahrenheit):
    rpc = bridge.rpc
    print("Configuration (canonical centidegrees C):", rpc.ovenConfig())
    previous_ready = False
    while True:
        s = rpc.ovenStatus()
        phase = s["phase"]
        if phase < 2:
            previous_ready = False
        if s["valid"]:
            if phase >= 2 and not previous_ready:
                print("UP TO TEMPERATURE (ready state observed)")
                previous_ready = True
            print(PHASES[phase], display(s["centicelsius"], fahrenheit),
                  "age", s["age_ms"], "ms")
        else:
            print("INVALID / SENSOR FAULT", s["fault"],
                  "age", s.get("age_ms", "no successful sample"))
        sleep(0.5)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default=PORT)
    parser.add_argument("--fahrenheit", action="store_true")
    parser.add_argument("--simulate", action="store_true")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--arm", nargs=4, type=float,
                        metavar=("TARGET", "LOWER", "UPPER", "HYST"))
    action.add_argument("--disarm", action="store_true")
    args = parser.parse_args()
    app = "OvenSimDemo" if args.simulate else "OvenDemo"
    bridge = PinBridge(port=args.port, expected_app=app,
                       expected_appver="1.0.0")
    try:
        bridge.connect()
        rpc = bridge.rpc
        if args.arm is not None:
            t, lo, hi, h = args.arm
            rpc.arm(target=to_cc(t, args.fahrenheit),
                    lower=to_cc(lo, args.fahrenheit),
                    upper=to_cc(hi, args.fahrenheit),
                    hyst=to_cc(h, args.fahrenheit, difference=True))
        elif args.disarm:
            rpc.disarm()

        # Monitoring can recover, but the optional write above is never replayed.
        while True:
            try:
                monitor(bridge, args.fahrenheit)
            except PinBridgeError as exc:
                print("Link failed:", type(exc).__name__, exc)
                print("Outcome uncertainty:", exc.outcome_unknown)
                bridge.close()
                answer = input("Restore known device; Enter to reconnect, q to quit: ")
                if answer.strip().lower() == "q":
                    break
                bridge.reconnect()
                # monitor() reacquires RPC and reads actual configuration.
                print("New session; reconcile device state")
    except KeyboardInterrupt:
        # If healthy, obtain last history; do not change the armed state.
        try:
            print("History (centidegrees C):", bridge.rpc.ovenHistory())
        except PinBridgeError:
            print("History unavailable")
    finally:
        bridge.close()


if __name__ == "__main__":
    main()
```

For the synthetic exercise, uncomment OVEN_SIMULATION before verifying and uploading the sketch. Use the correct application's serial port:

```sh
python oven_monitor.py --simulate --port /dev/ttyUSB0 --arm 175 165 190 2
```

The following equivalent inputs illustrate Fahrenheit conversion:

```sh
python oven_monitor.py --simulate --port /dev/ttyUSB0 --fahrenheit --arm 347 329 374 3.6
```

Only use one arm command for an active simulation. Ctrl+C exits the host and prints available history; it does not disarm the local controller. To explicitly disarm use --disarm (and --simulate for simulated firmware). If opening serial resets your board, a new connection may already see idle. Test in one connection using an interactive Python session or a test harness around the same RPC contract when checking active-state rejection/disarm. Restore hardware firmware by removing the simulation definition, rebuilding and connecting without --simulate. Without --arm or --disarm the program is a read-only monitor. A failed optional write is not retried; reconnect read-only and inspect the actual phase/configuration before deciding what to do.

The expected synthetic sequence includes ready at 175 °C, low at 164.75 °C through 166 °C, clear at 167 °C, high at 190.25 °C through 189 °C, clear at 188 °C, two direct opposite-side jumps, and a probe fault followed by a valid reading. Two missed conversions then produce a freshness fault, followed by a final valid value. Expected valid min/max for the complete nominal trace are 25.00 and 190.25 °C. The LED indicates ready as a level, so a host that reconnects after reaching target can observe the ready state without relying on an ephemeral notification.

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
