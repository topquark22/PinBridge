---
title: "Custom services"
permalink: /manual/custom-services/
section: manual
---

A custom service exposes a family of related, independently versioned application commands. It differs from named methods in that the service has its own contract name, version, numeric SMP group on a device, and numeric command IDs. A host that knows the service contract can use it across different sketches and local group assignments.

Custom services are appropriate for reusable peripheral libraries, compound applications and interfaces intended to evolve separately from a particular sketch. GPIO and named methods remain the simplest choices for individual signals and straightforward sketch-local RPC.

## Choose the service interface

Consider a hypothetical counter or temperature-control component. A custom service can specify commands to query state and set limits, with a documented schema and fixed error meanings. The same contract could be registered in several sketches, at different group numbers, without changing the command schema.

Design the contract before writing the handler:

| Element | Decision |
|---|---|
| Contract name | Stable namespace, preferably reverse-DNS style |
| Major/minor version | Major for incompatible changes; minor for compatible additions |
| Local group | A unique value in the application's custom range 256–65535 |
| Commands | Unique integer IDs 0–255 within the service |
| Operations | READ, WRITE, or both per command, with distinct documented schemas when necessary |
| Fields | Names, types, ranges, units, required/optional status, result meanings |
| Errors | Document specific nonzero service codes and what they mean |
| State and timing | Define effects, busy conditions, retry/reconciliation rules and execution bounds |

Avoid global assumptions about numeric group assignment. Group 256 in one sketch may describe a completely different interface in another. The host should resolve the name and version, not infer the contract from the group alone. If the same contract is registered more than once, the host can explicitly disambiguate the group.

## Register a custom service in firmware

The public types are in [PinBridgeServices.h](https://github.com/topquark22/PinBridge/blob/main/src/PinBridgeServices.h) and included by PinBridge.h:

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

A service name contains 1–40 printable non-space ASCII characters. Groups 0–255 are not available for custom registration. Use ServiceRead (1), ServiceWrite (2), or their combination (3) as declaration bits. The wire operation values are READ 0 and WRITE 2; these are returned by request.operation() when a handler needs to distinguish schemas.

The command table must be non-null and nonempty. The descriptor, command table, name and context must be long-lived, because PinBridge borrows them. Register the service and handler before begin(), and check registration success. In the current release a sketch can register up to four custom services. Descriptors with duplicate group IDs, invalid command tables, unsupported declaration bits or invalid names are rejected.

```cpp
// In setup(), after application initialization and before begin():
bool ok = bridge.registerService(counterService, handleCounter, &counter);
```

This illustrates the registration signature; the following complete example defines every referenced object. A registration does not invoke the handler.

## Worked example: CounterDemo

The [custom_service sketch](https://github.com/topquark22/PinBridge/blob/main/examples/custom_service/custom_service.ino) defines a simple, reusable counter contract. It owns an unsigned 16-bit counter in RAM and does not register GPIO resources.

| Contract field | Value |
|---|---|
| Application identity | CounterDemo 1.0.0 |
| Service name / version | org.example.counter 1.0 |
| Local group | 256 |
| Initial counter value | 0 |

| Command | Operation | Arguments | Result |
|---:|---|---|---|
| 0 | READ | No fields | value: current unsigned integer |
| 1 | WRITE | value: integer 0–65535 | Empty map |

Out-of-range counter values above 65535 give service-specific error 1 in group 256. Missing, incompatible or extra arguments give management error 3. This group-specific code is not the same as GPIO error 1 or NO_SESSION in group 65.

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

This implementation first defines the service and command table, then switches on the command in the handler. The framework validates the declared operation before invoking the handler. The handler inspects application fields before changing state, and documents its own error codes. It checks reply.putUInt to detect a failure to encode the result. For a command with both operations declared, branch on request.operation() as well as the command before choosing its schema.

Upload the actual custom_service example. All operations are in memory, so no separate GPIO wiring is required.

## Resolve and use a service on the host

On connection, the host discovers private contract metadata. A custom service is accessed through `bridge.service(name, *, major, minor=0, group=None)`.

```python
from pypinbridge import PinBridge

with PinBridge(port="/dev/ttyUSB0", expected_app="CounterDemo",
               expected_appver="1.0.0") as bridge:
    counter = bridge.service("org.example.counter", major=1)
    print(counter.info)
    before = counter.read(0)
    print("Before:", before["value"])
    result = counter.write(1, {"value": 42})
    print("Write result:", result)
    print("After:", counter.read(0)["value"])
```

If the sketch has just initialized its counter, expect Before: 0, Write result: {}, After: 42. A resumed connection may see a previously changed value. If multiple registered groups match the requested name and version, include `group=256` for this known sketch. The method resolves exactly one custom service. It checks the exact contract name and major and requires a minor at least as high as requested.

| Service handle member | Result |
|---|---|
| info | Immutable ServiceInfo record (group, name, major, minor) |
| read(command, arguments=None) | SMP READ; application result dictionary |
| write(command, arguments=None) | SMP WRITE; application result dictionary |

Custom handles do not expose standard management or built-in GPIO/method groups, and they are bound to the session in which they were resolved. Service metadata alone does not dynamically reveal commands, schemas or operation flags. The host knows those definitions from documentation or its service-specific wrapper.

Use explicit application identity checks as shown when controlling a known sketch. A known service contract may also be reused across sketches without tying all callers to one sketch version, but the service match does not verify wiring, units or any unrelated part of the application.

### Design a small client wrapper

For a larger host application, isolate the numeric command IDs behind a Python interface. This example works with any compatible service handle implementing the CounterDemo contract:

```python
class Counter:
    def __init__(self, service):
        self._service = service

    def value(self):
        return self._service.read(0)["value"]

    def set_value(self, value):
        if type(value) is not int or not 0 <= value <= 65535:
            raise ValueError("Expected an integer from 0 to 65535")
        self._service.write(1, {"value": value})
```

The host check is for convenience; the firmware must still validate every request because a different client could bypass this check. Reconstruct the wrapper with a newly resolved service handle after reconnect.

## The typed payload model

PinBridge private application commands use a single bounded, flat CBOR map. The C++ request and reply helpers shield sketch implementations from CBOR encoding details. The same model applies to named methods with a different routing field.

| Python type | C++ request accessor | C++ reply writer |
|---|---|---|
| int (nonnegative) | getUInt(key, uint64_t&) | putUInt(key, uint64_t) |
| int representable in int64_t | getInt(key, int64_t&) | putInt(key, int64_t) |
| bool | getBool(key, bool&) | putBool(key, bool) |
| str (valid UTF-8) | getText(key, const char*&, size_t&) | putText(key, const char*, size_t) |
| bytes | getBytes(key, const uint8_t*&, size_t&) | putBytes(key, const uint8_t*, size_t) |

Python integers may range from −2^63 through 2^64−1, subject to the selected C++ accessor and application range. True/False are real CBOR Booleans, not interchangeable with integer 0/1 in the typed integer getters. A host may pass `None` as the whole argument map to mean no arguments, but None as a field value is not supported. Arrays, nested maps, floats, tags and indefinite-length text/byte strings are also unsupported in the private application payloads.

Keys are strings of 1–24 printable non-space ASCII characters and must be unique. The protocol reserves sid, rc and err, plus method for named method calls. The library handles routing and session fields; never include them in application args or results.

The handler has `fieldCount()` and `has()` for schema validation. Getters return false if a key is missing, reserved, incompatible or unrepresentable. Consume a returned text/byte pointer only on success, using the returned byte length, not strlen() or assumed NUL termination. Request data is borrowed and valid only inside the callback. Copy bounded data into sketch-owned memory if it must outlive the invocation.

Reply writers return bool. Failed writes are sticky, so an encoding error is not corrected by adding different fields afterwards. A null string/data pointer is acceptable only for zero length. Do not use request/reply objects after the handler returns.

### Choose representations deliberately

If an application value is naturally fractional, define a unit and integer representation in the service contract. For example a hypothetical temperature query might return `centi_celsius` = 2350 to mean 23.50 °C. This is an example encoding convention, not a built-in temperature service. Choose scaling and range appropriate for the sensor, and document how rounding and invalid readings are handled.

For an array of measurements, instead of inventing implicit nested CBOR support, design an explicit bounded byte-string format or paged command. Document byte order, record size, maximum length and how complete data is recovered.

## Budget the message size

The firmware's CBOR payload has a maximum encoded size of 120 bytes because it uses 128-byte decoded SMP messages with eight-byte headers. The reference PyPinBridge transport has a normally effective request limit of 124 total bytes, or 116 available payload bytes. Keys, map headers, values and session fields all count against those limits. Inspect `bridge.capacity` instead of assuming a different transport supports the same request limit.

| Application map | Maximum application entries | Routing fields counted separately |
|---|---:|---|
| Custom request | 15 | sid |
| Named method request | 14 | sid and method |
| Successful result | 15 | sid |

Actual encoded size often constrains the message before the entry count. Avoid large text, long keys and large result maps. No automatic application-level fragmentation or pagination is provided. Serial transport continuation frames only carry a single bounded SMP packet; they do not turn a long application record into a series of logical requests.

A robust paging contract could, for example, define a READ command with an offset and bounded count, returning a chunk plus an explicit continuation indicator. The service author must define these fields and handle data changing between pages. This is a design pattern, not an existing PinBridge command.

## Error semantics and handler execution

Return one of the documented ServiceStatus factories:

| Return | Meaning |
|---|---|
| ServiceStatus::ok() | All application work completed; any result fields encoded |
| ServiceStatus::managementError(code) | Documented nonzero standard SMP management status |
| ServiceStatus::serviceError(code) | Nonzero code specific to the custom group |

Error responses replace partially built result maps. A successful result that does not fit receives standard MESSAGE_SIZE (7); an otherwise invalid reply receives INVALID (3). Returning a successful empty map is valid. The group-specific code zero is not valid. Named methods additionally reserve codes 1–255.

A general service error cannot prove that a callback made no change. The CounterDemo contract validates before mutation; a lost acknowledgement after a valid write could still leave the counter updated. Catch the documented error for the intended service:

```python
from pypinbridge import PinBridge, ServiceError

with PinBridge(port="/dev/ttyUSB0", expected_app="CounterDemo",
               expected_appver="1.0.0") as bridge:
    counter = bridge.service("org.example.counter", major=1)
    old = counter.read(0)["value"]
    try:
        counter.write(1, {"value": 65536})
    except ServiceError as exc:
        if (exc.group, exc.code) != (counter.info.group, 1):
            raise
        print("Counter value rejected")
    assert counter.read(0)["value"] == old
```

This checks one particular negative case of the known bench sketch. For a communication timeout or stale session, stop ordinary operations, recover, resolve a new handle and inspect state before deciding whether a new write is necessary. Consult [Troubleshooting]({{ '/manual/troubleshooting/' | relative_url }}).

Handlers run synchronously inside update(). Do not block waiting for another request, allocate large temporary buffers or retain library request objects. For asynchronous work, respond promptly and expose a documented status query; implement the continuing operation locally. The library does not roll back arbitrary sketch effects or automatically replay requests.

## Evolve and test a service

Retain the name and major when compatible additions only increment the minor. To change the meaning, expected type or behavior of an existing command incompatibly, update the major and document migration. Keep application identity and library release versions separate from this service contract.

Test at least:

- Exact name, major/minor negotiation and ambiguous group resolution.
- Success for allowed READ and WRITE commands and rejection of unsupported operations.
- Missing, extra, invalid and out-of-range fields before mutation.
- Largest supported encoded request and response, and rejection of oversized data.
- Correct custom error codes and uncertain outcomes after a disconnect.
- Session recovery and stale handle rejection.
- Actual behavior of hardware/peripherals or application state, independently of acknowledgement.

The [firmware custom-service specification](https://github.com/topquark22/PinBridge/blob/main/docs/SERVICES.md) and [client sketch-services specification](https://github.com/topquark22/PyPinBridge/blob/main/docs/SKETCH_SERVICES.md) provide exact descriptor, getter, writer and wire semantics.
