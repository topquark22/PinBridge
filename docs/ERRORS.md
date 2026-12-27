# Errors and recovery

[Documentation index](README.md)

Errors are returned in the SMP v2 response envelope for a request that
can be identified and answered. The group, command and sequence of the
response match the request, even when its error refers to a different
service group.

## Local Arduino API failures

The configuration and registration interfaces and begin() return
bool. A false return means that the requested action was rejected;
there is no separate local error-number accessor. Common causes are
active-server registration, duplicate or invalid descriptors,
exhausted registry capacity, invalid application strings, unsupported
baud rate or a transport that failed to begin. Check each result,
avoid starting a partially configured system, and choose the
application's local failure behavior. Earlier successful registrations
are not undone automatically.

## Standard management errors

The controller uses the SMP v2 top-level rc field with a nonzero
numeric management return code, e.g. `{"rc":3}`.

| Code | Meaning in PinBridge |
|---:|---|
| 3 | Invalid CBOR, argument shape/type, reserved request/reply key, invalid reply, invalid handler result |
| 5 | Group enumeration index or private metadata group not found |
| 7 | Successful response cannot fit the packet buffer |
| 8 | Unsupported group/command/operation |
| 12 | SMP request version too old |
| 13 | SMP request version too new |

Custom service/method handlers may explicitly return other documented
nonzero SMP management codes via ServiceStatus::managementError().
The table lists codes emitted by the built-in dispatcher, not every
standard SMP management error.

## Group-specific errors

A private service error has the form:

```text
{"err":{"group":64,"rc":3}}
```

Interpret the pair (group, rc), not the code alone. Error responses
omit the session field and do not contain partial results.

### GPIO (group 64)

| Code | Name | Meaning |
|---:|---|---|
| 1 | BAD_RESOURCE | Unknown resource name or discovery index |
| 2 | Reserved | Former numeric-pin contract error; not emitted by v2 |
| 3 | UNSUPPORTED | Callback absent, mode not advertised, or provider reports unsupported |
| 4 | BAD_MODE | Unsupported numeric mode value or provider rejects mode |
| 5 | BAD_VALUE | Out-of-range mode/value combination, digital value or PWM duty, or provider rejects value |
| 6 | NOT_CONFIGURED | Provider requires prior configuration |
| 7 | WRONG_MODE | Provider's current state does not allow operation |
| 8 | FAILED | Callback failed, returned an invalid status or produced an invalid analogue result |
| 9 | BUSY | Provider is temporarily busy |

### Metadata (group 65)

Code 1 (NO_SESSION) means missing, invalid or stale session token on
a stateful request. The actual error group is 65 even for a request
addressed to a GPIO resource, named method or custom application
group. No stateful handler is dispatched in that case.

### Methods (group 66)

Code 1 (BAD_METHOD) means an unrecognized name or descriptor index.
Codes 2–255 are reserved; 256–65535 are available for method-specific
errors. Consult the sketch's method contract, e.g. ThresholdDemo uses
256 for invalid setThreshold arguments.

### Application services (groups 256–65535)

Nonzero group errors are defined by the registered service contract.
A code used by one custom group need not mean the same thing in
another. PinBridge does not infer meanings or automatically retry
BUSY errors.

## Requests without a response

Corrupt CRC, malformed Base64, framing timeout, an inconsistent
length or a malformed SMP header can result in silent discard.
A serial timeout or unplugged cable may also prevent an otherwise
successful response from reaching the host.

A missing reply does not prove that a mutation failed. Once a
callback is invoked, it may have changed application state before
an error or communication failure. There is no transaction history,
deduplication or automatic rollback. A failed custom result encoding
cannot undo what the handler has done.

## Recover a connection

If a request times out, the host receives an unexpected or malformed
response, or the board resets:

1. Stop ordinary commands and invalidate cached resource/method/service
   bindings and assumptions about application state.
2. Reconnect or resynchronize the serial link. Allow bootloader and
   partial-frame timeout as appropriate.
3. Verify a fresh echo, communication parameters, metadata and
   compatible application/service versions.
4. Establish a new session token and rediscover named resources
   and methods.
5. Explicitly reconcile state: inspect available readbacks, reconfigure
   only resources that advertise MODE, and make deliberate application
   decisions before issuing any further mutations.

Never blindly retry a possibly executed callback. A callback error
also need not imply that no side effect occurred. Discovery, session
establishment, reconnect and host close do not release resources,
write outputs or reset sketch state. A hardware reset may of course
run the sketch initialization again.

If your application requires output deadlines, implement a local
fail-safe in the provider or sketch; no heartbeat is required by
PinBridge. The session token does not authenticate a host and is
not protection against a peer with serial access.

The [PyPinBridge error guide](https://github.com/topquark22/PyPinBridge/blob/main/docs/ERRORS.md)
describes the companion client's exception classes and its explicit
reconnect operation.
