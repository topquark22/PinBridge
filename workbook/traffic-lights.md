---
title: "4. Traffic light simulator"
permalink: /workbook/traffic-lights/
section: workbook
---

Make a tabletop traffic-light model with a pedestrian request button. This is strictly a low-voltage LED simulation, not a controller for vehicles, pedestrians, industrial equipment, or actual traffic signals.

## Prerequisites and equipment

Review [Debounce]({{ '/tutorials/debounced-switch/' | relative_url }}) and [Autonomous control]({{ '/tutorials/autonomous-control/' | relative_url }}). Install GPIOUtils. Use a Nano, four LEDs (red, amber, green and a separate pedestrian indicator), four 330 Ω resistors, one normally open button, breadboard, wires and USB data cable.

With USB disconnected, wire each LED from its assigned output through its own 330 Ω resistor to its anode, with cathode to GND.

| Nano pin | Connection |
|---|---|
| D3 | Red LED/resistor |
| D4 | Amber LED/resistor |
| D5 | Green LED/resistor |
| D6 | Pedestrian LED/resistor |
| D2 | Normally open push button to GND (INPUT_PULLUP) |


![Allowed model signal sequence; the pedestrian indicator is active only when the vehicle signal is red.]({{ '/assets/diagrams/workbook-traffic-lights.svg' | relative_url }})

## Requirements

1. Start in vehicle green with the pedestrian indicator off. The model stays green in the absence of requests.
2. Latch a new debounced pedestrian press. When the configured minimum green duration (3–15 seconds, default 5) has elapsed and a request is pending, start amber for two seconds.
3. After amber, show vehicle red and pedestrian walk for five seconds; then show vehicle red alone for one second before returning to green.
4. Vehicle indicators must never light simultaneously; the pedestrian indicator must never coincide with vehicle green or amber. Clear the pedestrian request when amber starts; a later request during amber, walk or all-red is retained for the next cycle.
5. Remote configuration changes the minimum green duration only, validates its range, and takes effect at the next green entry, not partway through the current interval.
6. Expose phase, pending flag, configured time and the active cycle's green duration. The local model continues if the host stops polling.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| T01 | Power up, do not press | Only green remains on after 15 s |
| T02 | Press before minimum green expires | Pending becomes true; transition occurs only after the minimum |
| T03 | Watch or film one full sequence | Amber 2 s; red+walk 5 s; red only 1 s; green; never conflicting lamps |
| T04 | Press and release during walk | A further complete crossing cycle occurs after next minimum green |
| T05 | Hold the button through more than one cycle | One edge produces one crossing request, not repeated requests |
| T06 | Change min green to 10 s while green; try 2999 or 15001 ms | Current interval unchanged; subsequent green uses 10 s; invalid values rejected |
| T07 | Close Python with a latched request; continue observing | Sequence completes locally if board remains powered and no reset occurs |

## Graduated hints

1. Write a state/outputs table on paper before writing any pin code.
2. Use one function that drives all four LEDs consistently when entering a phase. Turn incompatible lamps off before turning any new lamp on.
3. Debounce once per loop; maintain a latched request independently of the phase timer.
4. Store the entry timestamp and compare elapsed milliseconds. Snapshot the configured green duration when entering green.
5. A status getter should read existing state, not advance the cycle. A setter should modify the configured value, not the current phase.

## Extensions

Add a direction selector for a second model street, a separate countdown display, or a timed night mode. Build a transition-test harness that tests every allowed pair of phases; remain strictly within a bench simulation.


## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/traffic-lights/' | relative_url }}).
