---
title: "1. Reaction-time tester"
permalink: /workbook/reaction-time/
section: workbook
---

Build a reaction-time tester that measures the time between an unpredictable visual cue and a push-button response. The host starts trials, collects results and computes descriptive statistics. The measured time must not depend on serial round-trip latency.

## Prerequisites and equipment

Complete the [debounced switch]({{ '/tutorials/debounced-switch/' | relative_url }}) and [autonomous control]({{ '/tutorials/autonomous-control/' | relative_url }}) tutorials. Install GPIOUtils. Use a classic Nano, USB cable, normally open momentary button, breadboard and wires. Use the Nano's built-in L LED (D13).

With USB disconnected, wire the switch between D2 and GND. Enable the internal pull-up; pressing the switch should produce LOW.


![Trial state transitions; local timing runs independently of the Python host.]({{ '/assets/diagrams/workbook-reaction-time.svg' | relative_url }})

## Requirements

1. On an explicit host request, start a trial only when the button is released and no trial is active.
2. Wait a pseudorandom interval between one and three seconds without blocking the main loop. Then light the cue LED.
3. Timestamp the cue and the first debounced press locally. A press during the waiting interval is a false start; a trial ends as a timeout if no response arrives within five seconds of the cue.
4. Turn the cue off when the trial ends. Retain the outcome until the next trial or reset. Do not count a held button as multiple responses.
5. Expose a start action and a read-only status with distinct waiting, cue, completed, early and timeout outcomes. Return reaction time only for a successful response.
6. Collect at least five valid trials in Python and report their individual times, mean and median; exclude false starts and timeouts.

The milliseconds measured by this bench device include debounce and loop scheduling delays. This is not a calibrated human-performance instrument.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| R01 | Start with the switch released; watch the LED | Cue appears 1–3 seconds after arming, allowing small loop latency |
| R02 | Press after seeing the cue | LED goes out; exactly one nonnegative response time is available |
| R03 | Press before the cue | False start, no numeric result, LED remains off |
| R04 | Do not press after the cue for five seconds | Timeout, no result, LED off |
| R05 | Hold switch down and request a new trial; also request start while waiting | Both invalid requests rejected; no unintended second trial |
| R06 | Poll status slowly during a trial, or disconnect host without resetting the board | Local cue and response still operate; elapsed time is measured on Arduino |
| R07 | Collect five valid trials with one false start interspersed | Statistics use exactly five valid values |

## Graduated hints

1. Sketch a state machine before writing code; separate LED output from its trigger.
2. Use GPIOUtils Debounce and unsigned subtraction of millis() values. Keep reading the button even when waiting.
3. A start method can validate the current state, and a status method can return a small numeric state code plus an optional time.
4. Store the cue timestamp when you actually turn the LED on, not when the host sends its request.
5. Compare the current edge and timeout in a documented order; keep the Python polling interval out of the response-time calculation.

## Extensions

Compare distributions from several trial sets, plot a histogram, or add a local audible cue using a suitable low-current indicator. Consider how to measure and subtract systematic debounce latency.




## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/reaction-time/' | relative_url }}).
