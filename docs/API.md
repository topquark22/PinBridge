# Arduino C++ API reference

[Documentation index](README.md)

Include the public header in your sketch:

```cpp
#include <PinBridge.h>
```

The public types are in the global namespace. The other public headers
are [PinBridgeResources.h](../src/PinBridgeResources.h),
[PinBridgeServices.h](../src/PinBridgeServices.h) and
[PinBridgeTransport.h](../src/PinBridgeTransport.h).
Headers under src/detail are implementation details and are not a
stable application API.

## PinBridge

| Declaration | Behaviour |
|---|---|
| `PinBridge()` | Uses the default Arduino Serial transport. |
| `explicit PinBridge(PinBridgeTransport& transport)` | Uses a caller-supplied ordered byte transport. |
| `bool begin(unsigned long baud = 115200)` | Starts the transport and clears protocol/session state. |
| `void update()` | Cooperatively services receive, transmit and one complete request. |
| `void end()` | Stops the transport and clears protocol/session state. |
| `bool setApplicationInfo(const char* name, const char* version)` | Borrows the sketch identity and version. |
| `bool registerResource(const ResourceDescriptor& descriptor, void* context = nullptr)` | Registers one named resource. |
| `bool registerMethod(const MethodDescriptor& descriptor, ServiceHandler handler, void* context = nullptr)` | Registers one named callable method. |
| `bool registerService(const ServiceDescriptor& descriptor, ServiceHandler handler, void* context = nullptr)` | Registers one custom SMP service. |

PinBridge is not copyable or assignable. Normally create one instance
per sketch and one owner of its serial port. A default-constructed
instance shares the default Serial transport; do not run multiple
instances on that port.

## Lifecycle

```cpp
#include <PinBridge.h>

PinBridge bridge;
bool ready = false;

void setup() {
  // Initialize sketch-specific hardware and register the desired
  // resources, methods and services here.
  ready = bridge.setApplicationInfo("MySketch", "1.0.0")
       && bridge.begin();
}

void loop() {
  // Perform application work and sample local inputs here.
  if (ready) {
    bridge.update();
  }
}
```

This is a complete minimal server with no user resources. It exposes
standard SMP management and metadata only. See [GPIO](GPIO.md),
[Methods](METHODS.md) and [Services](SERVICES.md) to add callbacks.

- Construction does not open the serial port or configure pins.
- Set application identity and register the desired descriptors while
  inactive. Always check every returned bool; false means the requested
  action was not accepted. Registrations are not transactional, so
  earlier successful registrations remain if a later registration fails.
- begin() accepts only 115200 in the current implementation. It returns
  false if already active, if the application metadata is invalid, or
  if the transport fails to start. It does not wait for a host.
- Call update() regularly from loop(). Calls while inactive or nested
  within an existing update() are ignored. Callbacks are synchronous
  and run inside update(), not in an interrupt or worker thread.
- end() is ignored if inactive or called during update(). Otherwise it
  stops the transport, discards pending framing state and clears the
  session. It does not invoke release callbacks, alter hardware, or
  erase registered descriptors.
- A subsequent begin() reuses the existing registrations. There is
  no unregister, registry-clear or replace operation. While inactive,
  more valid registrations may be added if capacity remains.

## Application identity

setApplicationInfo() accepts nonempty NUL-terminated UTF-8 strings of
1–24 bytes each. The name and version are borrowed, not copied, and
must remain valid and unchanged while registered. Use string literals
or other long-lived storage. The default values are PinBridge and
the current library version (1.2.1).

Choose stable names and versions that describe the interface your
sketch exposes. A client can use them to reject an incompatible
sketch. They do not identify or authenticate an individual device.
Except for the default application identity, the application version,
library release, SMP version and service contract versions are independent.
See [Versioning and compatibility](COMPATIBILITY.md).

## Registration and lifetime

PinBridge stores pointers to descriptors and context objects, not
copies of their contents. Keep every descriptor, descriptor name,
service command table, supplied transport and context object valid
for as long as PinBridge can use it. Static const descriptors and
global or static application objects are convenient.

Do not register descriptors or context pointers to local variables in
setup() that will be destroyed on return. Do not modify registered
descriptors or strings, construct them in temporary storage, or pass
flash-only AVR PROGMEM pointers to these ordinary-memory APIs. Context
may be nullptr if a handler does not use it.

Registration returns false for invalid descriptors, duplicate names or
groups (within the relevant registry), capacity exhaustion or an active
server. Descriptors for GPIO resources and named methods are in separate
namespaces. A context can refer to any sketch-owned object; the handler
must cast it to the correct type.

See the individual references for descriptor fields, callbacks and
contract requirements:

- [ResourceDescriptor, ResourceBuilder, ResourceMode and ResourceStatus](GPIO.md)
- [MethodDescriptor and named method registration](METHODS.md)
- [ServiceDescriptor, ServiceCommand, ServiceHandler, ServiceStatus,
  ServiceRequest and ServiceReply](SERVICES.md)

## Custom transport

PinBridgeTransport is an abstract C++ interface:

```cpp
class PinBridgeTransport {
public:
  virtual ~PinBridgeTransport() {}
  virtual bool begin(unsigned long baud) = 0;
  virtual void end() = 0;
  virtual int readByte() = 0;
  virtual bool writeByte(uint8_t byte) = 0;
};
```

Implement readByte() to return 0–255 when a byte is available, or -1
when no byte can be read without waiting. writeByte() returns true
only when the supplied byte was consumed; false means transmit
backpressure and the same byte may be offered again. Never consume
a byte and then report false.

All transport operations must be nonblocking; the stream must preserve
byte order. Pass the transport instance by reference to the constructor
and ensure it outlives PinBridge. PinBridge still uses SMP serial
framing and requires baud 115200 at begin(). Supplying a different
transport does not enable unframed SMP, network security or
simultaneous clients.

Define PINBRIDGE_NO_DEFAULT_TRANSPORT consistently for the whole build
to omit the built-in Serial transport and default constructor.
See [Configuration](CONFIGURATION.md) for build flags.

## Scheduling and safety

Do not call delay(), perform long blocking peripheral transactions, or
wait for host activity inside callbacks. Limit work and return promptly;
offload ongoing operations to the sketch's own state machines. Return a
documented busy/error status when work cannot be completed as part of the
current callback. A reply failure provides no rollback of a completed
application operation. See [Architecture](ARCHITECTURE.md) and
[Errors](ERRORS.md).
