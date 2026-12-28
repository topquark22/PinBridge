# Custom SMP services and typed payloads

[Documentation index](README.md)

A custom service groups related commands into a separately versioned
application contract. Unlike named methods, the interface uses a
numeric SMP group and command ID for routing. This is useful for a
reusable peripheral library, a device-specific command family or a
larger application whose host client knows a versioned schema.

## Service registration

The public descriptor types in
[PinBridgeServices.h](../src/PinBridgeServices.h) are:

```cpp
struct ServiceCommand {
  uint8_t id;
  uint8_t operations;
};

struct ServiceDescriptor {
  uint16_t group;
  const char* name;
  uint16_t major;
  uint16_t minor;
  const ServiceCommand* commands;
  uint8_t commandCount;
};

using ServiceHandler = ServiceStatus (*)(const ServiceRequest& request,
                                         ServiceReply& reply,
                                         void* context);
```

A custom group must be in 256–65535 and unique within the registered
service set. IDs 0–255 are not available for custom registration.
Select the ID when composing services in the sketch; it is local to
that device rather than a globally assigned application identifier.

The contract name is a nonempty NUL-terminated string of 1–40
printable non-space ASCII characters. Use a stable namespace, such
as reverse DNS, and a stable major/minor version. More than one
service may use the same contract name with different group IDs.
The host should distinguish instances where necessary.

A command table is non-null and nonempty, and command IDs must be
unique within that table (0–255). A command's operations field is
ServiceRead (1), ServiceWrite (2), or the combination (3) if the
one command supports both operations. The values are declaration
bits, not the wire operation numbers.

Register the descriptor and non-null handler before begin():

```cpp
bool registerService(const ServiceDescriptor& descriptor,
                     ServiceHandler handler,
                     void* context = nullptr);
```

At most four custom services can be registered. Keep the descriptor,
command table, strings and context valid for the lifetime of the
registration. Registration does not run the handler.

Metadata publishes the contract name and major/minor version for each
registered application group. It does not publish the command table
or schemas. The service author documents the operations, field types,
units, constraints, results, errors and side effects. A host knows
the operation and schema before sending a command.

## Typed request and reply API

Methods and custom services use the same helper classes. They hide
the underlying CBOR implementation and operate on the library's
bounded buffers. Request and reply objects are valid only within
the handler. Never retain them or their borrowed data pointers.

### ServiceRequest

| Member | Behaviour |
|---|---|
| `uint8_t operation() const` | SMP wire operation (0 = READ, 2 = WRITE) |
| `uint8_t command() const` | Numeric command ID (2 for a named method invocation) |
| `uint8_t fieldCount() const` | Number of application argument fields, excluding routing fields |
| `bool has(const char* key) const` | Whether an accessible field exists |
| `bool getUInt(const char* key, uint64_t& value) const` | Unsigned CBOR integer, 0 through 2^64−1 |
| `bool getInt(const char* key, int64_t& value) const` | Signed or nonnegative integer representable in int64_t |
| `bool getBool(const char* key, bool& value) const` | CBOR Boolean (not integer 0/1) |
| `bool getText(const char* key, const char*& value, size_t& size) const` | Borrowed UTF-8 text and byte length |
| `bool getBytes(const char* key, const uint8_t*& value, size_t& size) const` | Borrowed binary data and byte length |

Getters return false if a key is missing, reserved, of the wrong
type, or cannot be represented in the requested type. Only use their
output parameters after a successful return. Integer getters do not
coerce Booleans or floats. Text pointers are not NUL-terminated;
compare or copy exactly the returned byte count rather than using
strlen() or strcmp() on the pointer. Empty strings are supported.
If data must persist after the handler, copy it into sketch-owned
bounded storage before returning.

### ServiceReply

| Member | Encoded value |
|---|---|
| `bool putUInt(const char* key, uint64_t value)` | Unsigned integer |
| `bool putInt(const char* key, int64_t value)` | Signed integer |
| `bool putBool(const char* key, bool value)` | Boolean |
| `bool putText(const char* key, const char* value, size_t size)` | UTF-8 text of the specified byte length |
| `bool putBytes(const char* key, const uint8_t* value, size_t size)` | Byte string of the specified length |

Each write encodes into the current reply buffer. Null pointers
are permitted only for zero-length strings. Failed writes are sticky
and prevent construction of a successful reply. Duplicate keys and
the complete application-result map are checked before transmission.
Always choose a bounded result, write fields only once, and check
the return values when further application work depends on encoding
success.

### Payload limits and reserved keys

The SMP message limit is 128 decoded bytes including the 8-byte
header. The maximum CBOR payload is therefore 120 bytes, including
the common session and all map/key encoding overhead.

The top-level request is one definite or indefinite-length CBOR map.
At most 16 entries are allowed; keys must be definite text strings of
1–24 printable non-space ASCII bytes. Values may be integers,
Booleans, definite valid UTF-8 text or definite byte strings. Duplicate
keys, trailing items, nested containers as values, tags, floats, null,
and indefinite-length strings are not supported. A CBOR integer must
also fit the requested C++ integer type to be read successfully.

- Custom service request: at most 15 application fields plus sid.
- Named method request: at most 14 argument fields plus sid and method.
- Successful application/method response: at most 15 application fields
  plus sid.

The keys sid, rc and err are reserved for protocol use. For named
methods, method is also reserved. The server supplies the session
field for successful stateful responses. Your handler never needs
to include it or verify it directly. All other field semantics
belong to the documented application contract. Standard group
enumeration and error responses can have nested protocol structures,
but custom handlers cannot emit nested results with the current API.

## ServiceStatus

A handler returns one of:

| Factory | Use |
|---|---|
| `ServiceStatus::ok()` | Successful operation; reply contains any result fields. |
| `ServiceStatus::managementError(uint16_t code)` | Standard SMP management error; use a documented nonzero code. |
| `ServiceStatus::serviceError(uint16_t code)` | Nonzero error specific to the invoked application group. |

ServiceStatus has fields code (uint16_t) and groupSpecific (bool).
A nonzero status replaces any partially built reply with an error.
A group-specific zero status is invalid. For custom services, document
your group-specific error numbers. Named method errors have additional
reserved-code rules (see [Methods](METHODS.md)). An oversized reply
which otherwise returned success produces standard message-size error
7; other failed or invalid successful replies produce error 3.
Error replies do not include the session token.

## Complete example: a counter service

The [custom_service example](../examples/custom_service/custom_service.ino)
defines contract org.example.counter, version
1.0, local group 256. It uses no GPIO. Command 0 is a read of the counter
and command 1 is a write of its new value. Both operate on sketch-owned
state. Error 1 in this application group means out of range.

```cpp
#include <PinBridge.h>

PinBridge bridge;
uint16_t counter = 0;
bool ready = false;

static const ServiceCommand counterCommands[] = {
  {0, ServiceRead},
  {1, ServiceWrite}
};

static const ServiceDescriptor counterService = {
  256, "org.example.counter", 1, 0, counterCommands, 2
};

ServiceStatus handleCounter(const ServiceRequest& request,
                            ServiceReply& reply, void* context) {
  uint16_t& value = *static_cast<uint16_t*>(context);
  switch (request.command()) {
    case 0:
      if (request.fieldCount() != 0) {
        return ServiceStatus::managementError(3);
      }
      if (!reply.putUInt("value", value)) {
        return ServiceStatus::managementError(7);
      }
      return ServiceStatus::ok();
    case 1: {
      uint64_t next;
      if (request.fieldCount() != 1 || !request.getUInt("value", next)) {
        return ServiceStatus::managementError(3);
      }
      if (next > UINT16_MAX) {
        return ServiceStatus::serviceError(1);
      }
      value = static_cast<uint16_t>(next);
      return ServiceStatus::ok();
    }
    default:
      return ServiceStatus::managementError(8);
  }
}

void setup() {
  ready = bridge.setApplicationInfo("CounterDemo", "1.0.0")
       && bridge.registerService(counterService, handleCounter, &counter)
       && bridge.begin();
}

void loop() {
  if (ready) {
    bridge.update();
  }
}
```

The dispatcher enforces the registered operation for each command before
invocation. If a command accepts both read and write, use
request.operation() within the handler to choose its operation-specific
schema. In either case the handler verifies all application arguments
before changing state.

With the CounterDemo sketch above running, a PyPinBridge host can use:

```python
from pypinbridge import PinBridge

with PinBridge(port="COM3", expected_app="CounterDemo",
               expected_appver="1.0.0") as bridge:
    counter = bridge.service("org.example.counter", major=1, group=256)
    counter.write(1, {"value": 42})
    print(counter.read(0)["value"])
```

For details of the companion service handle API, see
[PyPinBridge: sketch services](https://github.com/topquark22/PyPinBridge/blob/main/docs/SKETCH_SERVICES.md).

## Execution constraints

Handlers run synchronously inside update(). They must not block on a
serial operation or wait for another request. Validate keys and ranges
before narrowing values, touching hardware or mutating state. Avoid
large temporary buffers, recursion and dynamic allocation on AVR.

A handler may return an error after causing a side effect, or a
successful operation may lose its response. PinBridge cannot roll
back arbitrary sketch code or guarantee exactly-once delivery.
Design commands to have documented failure semantics and reconcile
state before retrying a mutation. See [Errors](ERRORS.md).
