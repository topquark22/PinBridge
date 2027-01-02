---
title: "Reference solution: Multi-controller monitoring system"
permalink: /workbook/solutions/multi-controller/
section: workbook
---

[Back to the exercise]({{ '/workbook/multi-controller/' | relative_url }}) · [Reference solutions index]({{ '/workbook/solutions/' | relative_url }})

Build this sketch twice. For the second board change the APP constant to "MonitorB" before compiling. The sketch's local LED threshold is deliberately fixed, and both nodes expose the same nodeStatus method.

The host creates two daemon-free threads, one per node, and each thread owns its own connection. An Event coordinates a graceful stop and a lock keeps output lines intact. A failed node retries the same port after a two-second interruptible wait. Reads are safe to repeat; there are no writes to replay. A wrong device is rejected by the configured identity. If a board is assigned a different port, stop and restart the host with the verified assignments.

## Arduino sketch

Save this complete sketch in a new Arduino sketch folder, verify and upload it to the Nano. Install the dependencies listed in the exercise. Close Serial Monitor before connecting Python.

```cpp
#include <PinBridge.h>

constexpr char APP[] = "MonitorA";  // Set to MonitorB for the second Nano.
PinBridge bridge;
uint16_t count = 0;
uint32_t seq = 0, sampledAt = 0;
bool on = false, ready = false;

void sample() {
  count = static_cast<uint16_t>(analogRead(A0));
  on = count >= 512;
  digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
  ++seq;
  sampledAt = millis();
}

ServiceStatus status(const ServiceRequest& request,
                     ServiceReply& reply, void*) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("seq", seq) || !reply.putUInt("value", count)
      || !reply.putBool("on", on)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor method = {"nodeStatus", ServiceRead};

void setup() {
  pinMode(A0, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  sample();
  ready = bridge.setApplicationInfo(APP, "1.0.0")
       && bridge.registerMethod(method, status)
       && bridge.begin();
}

void loop() {
  if (millis() - sampledAt >= 250) sample();
  if (ready) bridge.update();
}
```

## Python program

Save this as `multi_controller.py` and use the Python virtual environment from [Installation]({{ '/manual/installation/' | relative_url }}).

```python
import argparse
from datetime import datetime, timezone
from threading import Event, Lock, Thread
from pypinbridge import PinBridge, PinBridgeError

stop = Event()
output_lock = Lock()


def report(name, text):
    with output_lock:
        print(datetime.now(timezone.utc).isoformat(), name, text, flush=True)


def monitor(name, port):
    while not stop.is_set():
        try:
            with PinBridge(port=port, expected_app=name,
                           expected_appver="1.0.0") as bridge:
                rpc = bridge.rpc
                report(name, "connected; new session")
                previous = None
                while not stop.is_set():
                    status = rpc.nodeStatus()
                    if status["seq"] != previous:
                        report(name, str(status))
                        previous = status["seq"]
                    stop.wait(0.25)
        except PinBridgeError as exc:
            report(name, f"unavailable: {type(exc).__name__}: {exc}")
            stop.wait(2)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("port_a")
    parser.add_argument("port_b")
    args = parser.parse_args()
    if args.port_a.casefold() == args.port_b.casefold():
        parser.error("specify two different verified ports")

    workers = [
        Thread(target=monitor, args=("MonitorA", args.port_a)),
        Thread(target=monitor, args=("MonitorB", args.port_b)),
    ]
    for worker in workers:
        worker.start()
    try:
        while not stop.wait(0.5):
            if not all(worker.is_alive() for worker in workers):
                raise RuntimeError("A worker exited unexpectedly")
    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        for worker in workers:
            worker.join()


if __name__ == "__main__":
    main()
```

Run with your two actual ports in the order you verified. For example:

```sh
python multi_controller.py /dev/ttyUSB0 /dev/ttyUSB1
```

On Windows use the corresponding COM names. The port values are not physical serial numbers; identity checks are the second line of defense.

## Verification

Run the acceptance tests in the exercise; record actual observations rather than assuming a syntax-checked program has passed hardware tests.
