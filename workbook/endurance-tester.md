---
title: "5. Device endurance tester"
permalink: /workbook/endurance-tester/
section: workbook
---

Build a bench endurance tester that repeatedly toggles a digital output, verifies actual feedback, counts completed cycles and stops on a detected fault. A device under test is represented by an LED and a controlled electrical loopback. Do not connect a production machine, actuator, high-current load or external voltage to this exercise.

## Prerequisites and equipment

Review [Autonomous control]({{ '/tutorials/autonomous-control/' | relative_url }}) and [Custom services]({{ '/tutorials/custom-smp-service/' | relative_url }}). Use a Nano, USB cable, LED, 330 Ω resistor, 1 kΩ resistor, 10 kΩ resistor, maintained SPST switch and breadboard.

Disconnect USB power to assemble the circuit. D4 is the test output. Wire D4 through the 330 Ω resistor and LED (anode to resistor, cathode to GND). Separately wire D4 through 1 kΩ and the SPST switch to D5. Wire a 10 kΩ pull-down resistor between D5 and GND. D5 remains INPUT; with the switch closed, it follows D4. Opening the switch during a run deliberately creates a missing-HIGH feedback fault. Do not directly short D4 to ground.


![Safe bench fixture: D4 drives an LED and a switched, current-limited feedback path into D5, held LOW by a pull-down when opened.]({{ '/assets/diagrams/workbook-endurance-tester.svg' | relative_url }})

## Requirements

- Start idle, output LOW. Accept a host command to start 1–1000 cycles if idle or previously complete; reject new starts while running or faulted.
- Each cycle has a HIGH phase of at least 250 ms and a LOW phase of at least 250 ms. Verify feedback after 50 ms settling time in each phase and continue checking it during that phase.
- Count a cycle only after both phases have completed and provided correct feedback. On a mismatch latch a fault immediately when detected, drive output LOW and leave the completed count unchanged for the partial cycle.
- Stop after the requested number of successful cycles. An explicit stop command also drives LOW; it must not clear a latched fault.
- A separate explicit reset-fault command returns to idle only when stopped/faulted. It must not restart the device or imply the fault is physically repaired.
- Publish run mode, completed and requested cycle counts, current output command. The host records periodic progress; the test runs locally if the serial connection is lost.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| E01 | Close loopback switch; request 5 cycles | Five full HIGH/LOW cycles; output LOW; complete count 5 |
| E02 | Open loopback switch while HIGH or before next HIGH | Fault latched after settling; LED off; incomplete cycle not counted |
| E03 | Try start while faulted, then issue stop | Start rejected; stop leaves fault latched |
| E04 | Repair loopback; clear the fault; observe | Idle LOW until a separate new start |
| E05 | Try starting 0 or 1001 cycles, or restart while busy | Rejected without changing requested count or causing additional output |
| E06 | Start long run; issue stop after a few cycles | Idle LOW; completed count reflects completed cycles |
| E07 | Start a short run, close host while leaving board powered | Autonomous completion or latched feedback fault; output LOW |
| E08 | Reset board mid-run | Startup idle LOW and no automatic restart |

## Graduated hints

1. Define idle, HIGH, LOW, complete and fault states. Store mode, entry timestamp and counters locally.
2. Consolidate output changes in one entry function. If feedback differs after settling, fault before moving to the next phase. Thus a late iteration cannot count an unchecked cycle.
3. Treat the fault latch as an application decision distinct from the serial session and from a stop command.
4. A bounded custom service or named methods can expose the actions. Separate queries from writes; validate before modifying any state.
5. If a start request times out, do not assume the device did not start. Reconnect and read actual state before deciding to issue another start.

## Extensions

Build a simulated delayed-feedback provider, record phase errors and timestamps, or add a controlled stop after a cycle boundary. A real endurance fixture needs a safety-rated power stage, safe startup and independent shutdown appropriate to the equipment.


## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/endurance-tester/' | relative_url }}).
