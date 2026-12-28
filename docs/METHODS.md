# Named application methods

[Documentation index](README.md)

In addition to named GPIO resources, a sketch can register arbitrary
application-defined operations as named methods. A host cannot invoke
unregistered C++ functions, addresses or code. Registration exposes a
small explicit interface to the sketch's own logic.

Group 66 (org.pinbridge.methods, contract version 1.0) is advertised
only when at least one named method is registered. A method does not
require a custom group ID or GPIO resource.

## Register a method

```cpp
struct MethodDescriptor {
  const char* name;
  uint8_t operations;
};
```

The name syntax is the same as a GPIO resource: 1–24 ASCII characters,
starting alphanumeric and followed by alphanumeric, underscore,
period or hyphen. It is case-sensitive and must be unique within
the method registry. Resource and method names occupy separate
namespaces.

A method is registered with exactly one of ServiceRead (1) or
ServiceWrite (2), not both. Use ServiceRead for a query and ServiceWrite
for an operation with side effects. This is an interface convention;
PinBridge cannot verify the semantics of a C++ handler.

```cpp
bool registerMethod(const MethodDescriptor& descriptor,
                    ServiceHandler handler,
                    void* context = nullptr);
```

ServiceHandler is the same typed request/reply callback used by custom
services. Supply a non-null handler and long-lived descriptor and context.
Register before begin() and check for failure. The default capacity is
four methods. A successful registration does not invoke the handler.

## Method arguments and result

Each request contains a session identifier, the method name and a flat
map of argument fields. The handler sees only the arguments, not the
sid or method routing fields. It validates the argument count, names,
types, ranges and application state before performing an operation.
A successful method with no result fields behaves like a void method.

The handler may examine request.operation() (wire SMP READ = 0,
WRITE = 2) and request.command() (always 2 for a method invocation).
The descriptor uses the ServiceRead/ServiceWrite mask values, which
are not the same as the wire READ value.

Up to 14 user argument fields and 15 result fields are permitted,
subject to the 120-byte CBOR payload limit and encoding overhead.
The keys sid, method, rc and err are reserved; never put them in a
method reply or try to use them as arguments. See
[Typed payloads](SERVICES.md#typed-request-and-reply-api).

A method-specific error uses ServiceStatus::serviceError(code) with a
code from 256 to 65535. Codes 1–255 are reserved for the method service;
returning a group-specific status below 256, including zero, results in
standard invalid-argument error 3. Management errors use
ServiceStatus::managementError(code). Document your method's error
contract.

## Example: an object with a threshold

The complete [named_methods sketch](../examples/named_methods/named_methods.ino)
uses this pattern:

```cpp
ServiceStatus setThreshold(const ServiceRequest& request,
                           ServiceReply&, void* context) {
  uint64_t value;
  if (request.fieldCount() != 1 || !request.getUInt("value", value)
      || value > 1023) {
    return ServiceStatus::serviceError(256);
  }
  static_cast<Controller*>(context)->setThreshold(static_cast<uint16_t>(value));
  return ServiceStatus::ok();
}

static const MethodDescriptor setThresholdMethod = {"setThreshold", ServiceWrite};
```

The handler checks the entire application argument shape before calling
the actual Controller method; a remote integer is never narrowed before
range validation. In setup(), the sketch invokes:

```cpp
bridge.registerMethod(setThresholdMethod, setThreshold, &controller);
```

The example also registers a separate read method getThreshold and checks
all registration results before starting the server. The object is
owned by the sketch, not by PinBridge.

## Invoke from PyPinBridge

Upload named_methods and open the actual serial port. Discovery tells
the host method names and declared operation, not argument/result
schemas or C++ signatures; use the application identity/version and
its documented method contract.

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    print(bridge.methods())
    bridge.rpc.setThreshold(value=42)
    result = bridge.rpc.getThreshold()
    print(result["value"])
```

PyPinBridge selects the registered SMP operation automatically and
removes the verified session token from the result dictionary. Its
named-method API requires the expected application identity/version
to be configured or explicitly confirmed.

The keyword-argument interface is available in the current PyPinBridge
source. It accepts keyword arguments only and returns the same result
mapping as the explicit `bridge.call()` API. The latter remains useful
when the method name is determined programmatically and is supported by
the published PyPinBridge 1.0.0 release:

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    bridge.call("setThreshold", {"value": 42})
    result = bridge.call("getThreshold")
    print(result["value"])
```

For RPC-only applications, the current PyPinBridge source also provides
an `RPC` context manager that owns the connection and skips GPIO discovery
by default:

```python
from pypinbridge import RPC

with RPC(port="COM3", app="ThresholdDemo", appver="1.0.0") as rpc:
    rpc.setThreshold(value=42)
    print(rpc.getThreshold()["value"])
```

The `app` and `appver` arguments are aliases for `expected_app` and
`expected_appver`. See the [PyPinBridge methods guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/SKETCH_SERVICES.md)
for the full invocation and connection-lifetime semantics.

For complex interfaces shared across sketches or libraries, prefer a
[custom versioned SMP service](SERVICES.md). Use named methods for
straightforward sketch-local RPC. In both cases the handlers execute
synchronously inside update(); neither mechanism schedules work on a
background thread.
