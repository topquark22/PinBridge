---
title: "Named methods"
permalink: /manual/methods/
section: manual
---

A named method is a sketch-registered callable operation. Whereas a GPIO resource represents a signal or control with standard operation names, a method lets the sketch expose its own application-specific actions and queries.

For example, rather than giving a host independent control of several pins involved in an alarm, the sketch can expose a method that sets a threshold and enforces the application's permitted range. The sketch remains responsible for how that threshold is used.

## Design the application contract

Before writing the C++ handler, decide:

- A stable application identity and version.
- The name and operation type of every method.
- Argument names, types, ranges, units and required/optional status.
- The result fields, their meanings and failure statuses.
- The side effects and behavior if an operation is rejected, interrupted or repeated.

Method names use the same 1–24 character ASCII rules as GPIO resources. They are unique within the method registry; a resource and a method may share a name. Choose names meaningful to the application instead of exposing arbitrary C++ addresses or implementation details.

Named methods run through group 66 (`org.pinbridge.methods`, version 1.0). The group is exposed only when at least one method is registered. No custom SMP group or command ID is needed for each method.

## Query or mutation?

Each MethodDescriptor declares exactly one operation.

| Declaration | Meaning | On the wire |
|---|---|---|
| ServiceRead (1) | A query, without application-observable side effects | SMP READ (0) |
| ServiceWrite (2) | An action that can change application state | SMP WRITE (2) |

These declaration bits are not the wire operation numbers. PinBridge dispatches only the declared operation; the sketch must implement the semantics faithfully. A read should normally be safe to repeat, and a write should document its effects. The protocol itself cannot detect side effects in arbitrary C++ code or guarantee exactly-once execution.

In particular, a getter should not unexpectedly toggle a relay or clear an alarm merely because it was queried.

## Register a handler

The firmware declaration is:

```cpp
struct MethodDescriptor {
  const char* name;
  uint8_t operations;
};

bool registerMethod(const MethodDescriptor& descriptor,
                    ServiceHandler handler,
                    void* context = nullptr);
```

The last declaration is a member of PinBridge. ServiceHandler is a typed callback that accepts a const ServiceRequest&, a ServiceReply& and a void* context, and returns ServiceStatus. The context points to a sketch-owned object when needed.

Register a long-lived descriptor and handler before begin(). If passing an object pointer, ensure it has the same lifetime as the registration and cast it back to its correct type. The default method registry capacity in 1.2.1 is ten. A registration does not call the method.

### Example contract: ThresholdDemo

The provided named_methods example wraps a sketch-owned Controller object with two methods:

| Method | Operation | Arguments | Successful result |
|---|---|---|---|
| setThreshold | WRITE | value: unsigned integer 0–1023 | Empty map |
| getThreshold | READ | None | value: current unsigned threshold |

The application identity is ThresholdDemo 1.0.0. A malformed or out-of-range setThreshold argument returns group 66 application error 256; a getThreshold request with arguments returns management error 3.

The following complete sketch is based on the [named_methods example](https://github.com/topquark22/PinBridge/blob/main/examples/named_methods/named_methods.ino). The read handler explicitly checks reply encoding success before returning:

```cpp
#include <PinBridge.h>

class Controller {
public:
  void setThreshold(uint16_t value) {
    threshold_ = value;
  }

  uint16_t threshold() const {
    return threshold_;
  }

private:
  uint16_t threshold_ = 0;
};

PinBridge bridge;
Controller controller;
bool ready = false;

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

ServiceStatus getThreshold(const ServiceRequest& request,
                           ServiceReply& reply, void* context) {
  if (request.fieldCount()) return ServiceStatus::managementError(3);
  if (!reply.putUInt("value", static_cast<Controller*>(context)->threshold())) {
    return ServiceStatus::managementError(7);
  }
  return ServiceStatus::ok();
}

static const MethodDescriptor setThresholdMethod = {"setThreshold", ServiceWrite};
static const MethodDescriptor getThresholdMethod = {"getThreshold", ServiceRead};

void setup() {
  ready = bridge.setApplicationInfo("ThresholdDemo", "1.0.0")
       && bridge.registerMethod(setThresholdMethod, setThreshold, &controller)
       && bridge.registerMethod(getThresholdMethod, getThreshold, &controller)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

The Controller object holds its own state independently of the connection. The setter validates the **full shape, type and range** of the incoming argument before casting to uint16_t. The getter rejects extra fields instead of silently accepting a request with the wrong schema.

The handler receives an opaque context rather than a pointer to arbitrary host-controlled memory. The sketch decides which object the context points to at registration.

Upload the provided example, or this variant with an explicit encoding check, before trying the host code. This example does not register GPIO at all, so group 64 is absent.

## Typed arguments, results and statuses

The request delivered to the handler has already had routing fields interpreted. It exposes only the application arguments; never try to supply or parse the session or method name as an ordinary argument.

| Request member | What to check |
|---|---|
| fieldCount() | Exact number of application fields where the schema is fixed |
| has(key) | Whether an allowed optional key is present |
| getUInt(key, uint64_t&) | Unsigned integer; validate application range before narrowing |
| getInt(key, int64_t&) | Integer representable in int64_t |
| getBool(key, bool&) | True CBOR Boolean, not integer 0/1 |
| getText(key, const char*&, size_t&) | UTF-8 text pointer and byte count |
| getBytes(key, const uint8_t*&, size_t&) | Binary pointer and byte count |
| operation() | Incoming wire operation (READ 0 or WRITE 2) |
| command() | Always 2 for a named method invocation |

Getters return false for missing fields, wrong types or out-of-range representation. Text is not necessarily NUL-terminated; use the returned length. Borrowed pointers and request/reply objects are valid only during the callback. Copy bounded data into sketch-owned storage if you need it afterwards.

Use `reply.putUInt`, `putInt`, `putBool`, `putText` and `putBytes` to encode results. Check their bool returns. A successful method that returns no result fields produces an empty dictionary on the host.

Return `ServiceStatus::ok()` on success, a documented nonzero standard management error with `ServiceStatus::managementError(code)`, or a method-specific code using `ServiceStatus::serviceError(code)`.

Group 66 codes 1–255 belong to the framework; your application method error codes must be in 256–65535. The dispatcher reports BAD_METHOD (1) for an unknown method. Code 256 in ThresholdDemo is a contract-specific invalid setter argument, not a generic SMP error number. Always interpret the group and code together.

Maps are flat. Named methods may have at most 14 application argument fields (the other entries are routing fields) and at most 15 application result fields, with tighter encoded packet bounds. The keys sid, method, rc and err are reserved. See [Custom services]({{ '/manual/custom-services/' | relative_url }}) for the complete type and packet-budget guidance; named methods and services use the same request/reply helpers.

## Discover and invoke named methods

Connect to the sketch and confirm its exact application identity. Discovery returns MethodInfo records with the declared MethodOperation, not the C++ function signature or the argument schema.

```python
from pypinbridge import MethodOperation, PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="ThresholdDemo",
               expected_appver="1.0.0", discover_gpio=False) as bridge:
    for name, info in bridge.methods().items():
        print(name, info.ops)
        if info.ops is MethodOperation.READ:
            print("Query:", name)

    bridge.call("setThreshold", {"value": 42})
    result = bridge.call("getThreshold")
    print(result["value"])
```

Expected final output: 42. The initial method list should contain setThreshold (WRITE) and getThreshold (READ). No method is executed merely by calling `methods()`. The client selects the wire operation from the registered declaration, verifies the response session and returns the application result dictionary. The call to setThreshold returns an empty dictionary, not Python None.

`call(name, arguments=None)` is useful when names or parameters are selected dynamically. It is also supported in the released PyPinBridge 1.0.0 client. PyPinBridge 1.1.0 adds a keyword-argument [RPC interface]({{ '/manual/rpc/' | relative_url }}) as a convenient equivalent.

You can inspect an unknown controller without configuring an identity, then explicitly confirm the known contract using `bridge.expect_application("ThresholdDemo", "1.0.0")`. Do not automatically confirm whichever identity happened to be found. A mismatch should cause the application to stop rather than issue a possibly unintended mutation.

## Method-specific validation and failures

Try an invalid value only on this bench example (not real equipment). The following program deliberately invokes setThreshold with an out-of-range value, handles the documented error and checks the threshold with a read.

```python
from pypinbridge import PinBridge, ServiceError

with PinBridge(port="/dev/ttyUSB0", expected_app="ThresholdDemo",
               expected_appver="1.0.0") as bridge:
    old = bridge.call("getThreshold")["value"]
    try:
        bridge.call("setThreshold", {"value": 1024})
    except ServiceError as exc:
        if (exc.group, exc.code) != (66, 256):
            raise
        print("Threshold rejected by ThresholdDemo")
    assert bridge.call("getThreshold")["value"] == old
```

This code demonstrates a particular handler whose failure path validates before mutation. It is not a general promise that service errors preserve state. For a timeout or session fault do not call ordinary methods until the client has recovered and state has been reconciled.

## Keep local control local

Handlers execute synchronously inside update(). Use them to make bounded, well-defined changes to application state or read previously sampled values. Do not wait in a handler for another host request or a long sensor conversion. For an operation that takes time, design a method that starts it and a query that reports status, with the ongoing work handled by the sketch's loop.

A session close or reconnect does not reset the Controller object unless the board itself resets or the sketch performs that action. Design deadlines for important outputs locally. In particular, do not depend on receipt of a subsequent host command to stop an unsafe action.

For more complex reusable families of versioned commands, see [Custom services]({{ '/manual/custom-services/' | relative_url }}). The [firmware named-method reference](https://github.com/topquark22/PinBridge/blob/main/docs/METHODS.md) and [Python sketch-services reference](https://github.com/topquark22/PyPinBridge/blob/main/docs/SKETCH_SERVICES.md) specify the exact registration and invocation API.
