---
title: "Remote procedure calls"
permalink: /manual/rpc/
section: manual
---

Remote procedure call (RPC) is the host-facing form of the named-method mechanism described in [Named methods]({{ '/manual/methods/' | relative_url }}). It lets a Python program invoke a registered Arduino operation using natural function-call syntax.

The function still executes on the Arduino. RPC is not Python code execution on the microcontroller, reflection over its C++ symbols or a different protocol. It is a convenient interface to the same validated SMP named-method calls.

## Choose an invocation style

PyPinBridge offers three equivalent ways to call a named method. Select the appropriate one for your application structure.

| Style | Example | Use when |
|---|---|---|
| Explicit call | bridge.call("add", {"a": 17, "b": 25}) | Method name or argument map is selected dynamically |
| Proxy on an existing connection | bridge.rpc.add(a=17, b=25) | RPC shares a connection with GPIO and other services |
| RPC context manager | with RPC(...) as rpc: | Application needs only named-method calls, and the context should own its connection |

The explicit call API exists in PyPinBridge 1.0.0. RPCProxy and the RPC context manager are available in 1.1.0 and use exactly the same invocation, validation and error semantics. All return application result dictionaries.

## Example: a C++ function called from Python

Upload the paired [RPC demonstration sketch](https://github.com/topquark22/PyPinBridge/blob/main/examples/rpc/rpc.ino) found in the PyPinBridge source archive or checkout. It exposes a single method add, with application identity `RpcDemo`, version `1.0.0`.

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

The ordinary C++ add function accepts two signed 16-bit integers and returns a signed 32-bit sum. The adapter is a registered READ method because the computation has no application-observable side effects. It checks both wide arguments before narrowing and returns a result field. Arithmetic remains on the board; the Python program only supplies data and receives a result.

No external hardware is needed. No GPIO service is registered by this sketch.

### RPC-only client

```python
from pypinbridge import RPC

with RPC(port="/dev/ttyUSB0", app="RpcDemo", appver="1.0.0") as rpc:
    reply = rpc.add(a=17, b=25)
    print(reply)
    print(reply["result"])
```

Expected result:

```text
{'result': 42}
42
```

Argument names are the documented contract field names, not necessarily the original C++ parameter names. Arguments must be passed as keyword arguments. For example, `rpc.add(17, 25)` is not supported. There is no automatic conversion to the exact return scalar; extract the field from the result dictionary.

The RPC context opens a PinBridge connection on entry and returns its RPCProxy. It skips GPIO discovery by default unless a configured GPIO mapping requires it. The context closes the connection on exit without executing an extra application operation.

## RPC on a shared connection

The explicit call and keyword-argument proxy can be mixed freely on one bridge. This example opens a connection to RpcDemo, inspects the catalogue and invokes the same operation twice through different APIs.

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="RpcDemo",
               expected_appver="1.0.0") as bridge:
    print(bridge.methods())
    print(bridge.call("add", {"a": 17, "b": 25})["result"])
    print(bridge.rpc.add(a=-10, b=3)["result"])
```

Expected numerical results are 42 and -7. With a sketch exposing additional GPIO or custom services, use the same bridge for those operations rather than constructing a second RPC client for the same port. The named-method API checks the sketch's application identity exactly.

### Dynamic names and keyword arguments

For a name that is dynamically selected, not a Python identifier or collides with an attribute of the proxy, use bracket access or the explicit call:

```python
from pypinbridge import RPC

with RPC(port="/dev/ttyUSB0", app="RpcDemo", appver="1.0.0") as rpc:
    method_name = "add"
    arguments = {"a": 22, "b": 20}
    print(rpc[method_name](**arguments)["result"])
```

Bracket syntax also supports a registered protocol name such as `"get-value"` or a Python keyword such as `"class"` if that sketch actually registers it. A field name not expressible as an ordinary Python keyword can likewise be supplied using a dictionary and `**`.

Obtaining a callable does not perform discovery or verify that the name exists. `hasattr` or `dir` on the proxy is not a useful remote catalogue. Use `bridge.methods()` on a connected bridge. An unknown method fails when invoked, not necessarily when looked up.

## Explicit connection lifetime

For a service or interactive program that does not use a with block, hold the RPC owner separately from the proxy:

```python
from pypinbridge import RPC

client = RPC(port="COM6", app="RpcDemo", appver="1.0.0")
try:
    rpc = client.connect()
    print(rpc.add(a=17, b=25)["result"])
finally:
    client.close()
```

Repeated connect while READY reuses the session. After a fault, close the owner and reconnect explicitly when appropriate; obtain a fresh proxy and any saved method callables. A stale proxy is not automatically rebound to a new session. The RPC context manager does not silently reconnect or retry application operations.

## Use a configuration file

The RPC constructor accepts the same connection settings as PinBridge. Its app and appver arguments are aliases for expected_app and expected_appver. Do not supply both spellings for one setting.

To keep port and identity outside the program, save `rpc.toml`:

```toml
[connection]
port = "/dev/ttyUSB0"

[device]
app = "RpcDemo"
appver = "1.0.0"
```

```python
from pypinbridge import RPC

with RPC(config="rpc.toml") as rpc:
    print(rpc.add(a=-32768, b=-32768)["result"])
```

The result is -65536, because the C++ result is a signed 32-bit integer, not the original 16-bit argument type. An environment-selected file also works: set PYPINBRIDGE_CONFIG to the file and construct RPC() without connection arguments. See [Configuration]({{ '/manual/configuration/' | relative_url }}) for precedence and platform-specific commands.

### Verify boundary cases

The paired RPC example is specifically designed for signed 16-bit arguments. These values illustrate the contract; a later application may have entirely different ranges.

| a | b | Expected result |
|---:|---:|---:|
| 17 | 25 | 42 |
| -10 | 3 | -7 |
| 32767 | 32767 | 65534 |
| -32768 | -32768 | -65536 |

The adapter rejects an argument outside −32768 through 32767, missing/extra fields and incompatible types. Its invalid-argument management error code is 3. No GPIO write or persistent state change is involved in this test. To run the supplied command-line client after extracting the matching PyPinBridge source archive:

```sh
python examples/rpc/rpc.py --port /dev/ttyUSB0 17 25
```

Expected output: `17 + 25 = 42`. The script itself first validates signed 16-bit bounds, then invokes the Arduino method.

## Application semantics and failure

An RPC method may be a mutation rather than a pure function. A Write method such as ThresholdDemo's setThreshold (discussed in [Named methods]({{ '/manual/methods/' | relative_url }})) can alter state before a response is sent. A return of `{}` is a successful method with no application fields; a timeout does not by itself mean the method did not execute. Check the contract, handle errors and reconcile state before repeating uncertain operations.

Results are small flat maps with supported CBOR scalar, text or byte-string values. Remote methods do not accept arbitrary Python objects, positional arguments, lists, floating-point values or an unlimited result. See [Custom services]({{ '/manual/custom-services/' | relative_url }}) for the shared typed-payload rules.

When a remote mutation can affect resources, existing RPi.GPIO compatibility bindings may be invalidated; set them up again before using the facade. When a session is lost, obtain a new proxy after recovery. Do not reuse an old callable captured from the prior session.

For reusable multi-command interfaces with their own versioned schemas, use [custom services]({{ '/manual/custom-services/' | relative_url }}) instead of constructing a large set of unversioned method names. Consult the [Python sketch-services reference](https://github.com/topquark22/PyPinBridge/blob/main/docs/SKETCH_SERVICES.md) and [RPC example](https://github.com/topquark22/PyPinBridge/blob/main/examples/rpc/README.md) for exact API behavior.
