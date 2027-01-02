---
title: "7. Multi-controller monitoring system"
permalink: /workbook/multi-controller/
section: workbook
---

Build a host program which monitors two independent Arduino controllers over their USB serial ports. Each controller owns its own sensor and indicator; the host displays both data streams while preserving identity and connection boundaries.

## Prerequisites and equipment

Review [Object state]({{ '/tutorials/object-state/' | relative_url }}), [Analog input]({{ '/tutorials/analog-pwm/' | relative_url }}), [Session recovery]({{ '/tutorials/session-recovery/' | relative_url }}) and [Installation]({{ '/manual/installation/' | relative_url }}).

Use two classic Nanos, two USB data cables, two breadboards, two 10 kΩ potentiometers and jumper wires. Each Nano uses its onboard LED. With USB disconnected, wire each pot's outer contacts to that board's 5V and GND and its wiper to the board's A0. Keep each separate; do not connect the two boards' power pins together.

Upload a sketch with a distinct application identity to each (for example MonitorA and MonitorB, version 1.0.0). Both implement the same named-method contract. Identify their actual separate serial ports in Arduino IDE.


![The two workers own separate connections; a fault in one link does not block acquisition in the other.]({{ '/assets/diagrams/workbook-multi-controller.svg' | relative_url }})

## Requirements

- Each Arduino samples its own potentiometer every 250 ms and lights its own LED when a locally measured count is at least 512.
- Expose each node's sample sequence number, value and indicator state as a coherent status reply.
- The Python host associates each port with an expected application identity and maintains one independent PinBridge instance per node. Never reuse a session-bound proxy for a different node.
- Display both independently, including node name and timestamp; a failed node must not stall the other node's polling for the duration of retries or startup. A thread per controller is one reasonable design.
- On a link failure, mark only the affected node unavailable. Attempt read-only reconnection on a bounded, documented cadence, require the same expected identity, and reacquire a fresh proxy. Do not replay any previous mutation.
- On Ctrl+C, stop polling and close both sessions. If the OS assigned a different port, require the operator to identify it; do not scan and silently substitute another controller.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| M01 | Connect both nodes, move only A's pot | A changes, B continues independently; A indicator changes at the threshold |
| M02 | Identify the displayed sequence and timestamps | Both labelled correctly; repeated reads do not imply new samples |
| M03 | Unplug A while both are monitored | A unavailable; B continues showing current values |
| M04 | Restore A on the same port | A rediscovers matching identity and resumes with a new session; sequence may reset |
| M05 | Swap the expected port assignments in a new run | Identity mismatch, no values attributed to the wrong node |
| M06 | Reset B while leaving A powered | B recovers, A unaffected |
| M07 | Press Ctrl+C, then reopen the port with another application | Both sessions close; allow outstanding bounded attempts to finish |

## Graduated hints

1. Treat a pair of (expected application, serial port) as a node specification; label every result with that identity.
2. Keep the PinBridge object and its RPC proxy owned by a single worker. Communicate with the UI using a synchronized output, queue or other thread-safe mechanism.
3. When opening a context manager succeeds, discover the new proxy within that context. On error, close or leave the context before attempting another connection.
4. A stop Event allows both normal poll waits and retry waits to end early. Blocking serial transactions still take their bounded timeout to finish.
5. A reconnect is not proof that the device kept its previous state. Treat counters as scoped to the session/reset and do not confuse old data with new measurements.

## Extensions

Use three controllers, place results in separate CSV logs, add a host dashboard, or use a supervised per-node configuration operation that checks application identity and performs readback.


## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/multi-controller/' | relative_url }}).
