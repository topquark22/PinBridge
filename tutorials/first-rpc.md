---
title: "1. Call a C++ function from Python"
permalink: /tutorials/first-rpc/
section: tutorials
---

The shortest route into PinBridge is to call an ordinary C++ function on the microcontroller from Python. This project does not involve GPIO or external circuitry. It establishes a complete request/reply path before we introduce physical hardware.

## Objectives and equipment

- Use the PinBridge library and PyPinBridge's RPC interface.
- Register a side-effect-free method; send two signed integers and return their sum.
- Recognize the difference between the C++ function and the adapter that makes it remotely callable.

You need a classic Arduino Nano (ATmega328P), USB data cable and a host with the libraries installed. Follow [Installation]({{ '/manual/installation/' | relative_url }}) if necessary. Connect only USB; there is no additional wiring.

The application contract is `RpcDemo` version `1.0.0`. The method `add` is READ, accepts signed 16-bit arguments `a` and `b`, and returns a signed 32-bit `result`.

## Arduino sketch

Create a new sketch named `first_rpc` and replace its contents with the following. Verify and upload it to the classic Arduino Nano. Close Serial Monitor before running the host program.

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

// An ordinary C++ function that runs on the Arduino.
int32_t add(int16_t a, int16_t b) {
  return static_cast<int32_t>(a) + static_cast<int32_t>(b);
}

// Adapt the RPC request and reply to the C++ function.
ServiceStatus callAdd(const ServiceRequest& request,
                      ServiceReply& reply, void*) {
  int64_t a, b;
  if (request.fieldCount() != 2
      || !request.getInt("a", a) || !request.getInt("b", b)
      || a < INT16_MIN || a > INT16_MAX
      || b < INT16_MIN || b > INT16_MAX) {
    return ServiceStatus::managementError(3);
  }

  int32_t result = add(static_cast<int16_t>(a), static_cast<int16_t>(b));
  if (!reply.putInt("result", result)) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

// add has no side effects, so it is registered as a READ method.
static const MethodDescriptor addMethod = {"add", ServiceRead};

void setup() {
  ready = bridge.setApplicationInfo("RpcDemo", "1.0.0")
       && bridge.registerMethod(addMethod, callAdd)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```


## Python program

Save this as `first_rpc.py` in your host working directory. Set `PORT` to the Nano's actual serial port (for example `"COM6"` on Windows). Run it using the virtual environment described in [Installation]({{ '/manual/installation/' | relative_url }}).

```python
from pypinbridge import RPC

PORT = "/dev/ttyUSB0"

with RPC(port=PORT, app="RpcDemo", appver="1.0.0") as rpc:
    for a, b in [(17, 25), (-10, 3), (32767, 32767)]:
        result = rpc.add(a=a, b=b)["result"]
        print(f"{a} + {b} = {result}")
        assert result == a + b
```

```sh
python first_rpc.py
```

## Observe the result

```text
17 + 25 = 42
-10 + 3 = -7
32767 + 32767 = 65534
```

If there is a connection or identity error, check the uploaded sketch, cable and port. Do not open Serial Monitor to inspect these requests: the interface is binary.

## How it works

The function `add` would work in an ordinary Arduino sketch with no PinBridge code. The `callAdd` handler reads two CBOR integer fields, checks their range, calls the function, and encodes the result. Widening before addition prevents 16-bit overflow on the AVR. The static descriptor gives the function a remotely visible name and classifies it as a read.

The host verifies the sketch identity and discovers the method. The proxy converts keyword arguments to a map and chooses the declared operation. The return value is a dictionary, not a bare integer. The function runs **on the Arduino**, synchronously when `bridge.update()` dispatches the request; the host is not compiling or executing C++ remotely.

## Experiments

- Try two negative numbers including -32768. Check the result against Python.
- Temporarily supply an out-of-range argument such as 32768; the handler rejects it.
- Add a pure `subtract` function and a separate handler and descriptor. Register it before `begin()`, then call it from Python.

See [Named methods]({{ '/manual/methods/' | relative_url }}) and [RPC]({{ '/manual/rpc/' | relative_url }}) for the complete contract.
