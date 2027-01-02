---
title: "3. Light intensity logger"
permalink: /workbook/light-logger/
section: workbook
---

Design a relative light-intensity logger using a photoresistor (LDR). The controller samples consistently, while the host calibrates relative levels, records timestamped data and displays a simple trend.

## Prerequisites and equipment

Review [Potentiometer and PWM]({{ '/tutorials/analog-pwm/' | relative_url }}). Use the classic Nano, USB cable, one photoresistor, 10 kΩ resistor, breadboard and jumper wires. Disconnect USB before wiring.

Connect the LDR from Nano 5V to the A0 measurement node and the 10 kΩ resistor from the measurement node to GND. The divider voltage usually increases with illumination. Use only a passive LDR, not a module with unspecified output voltage. No additional light source is required; use ambient room light and shade it with your hand.


![Voltage divider: photoresistor above A0 tap and 10 kilohm resistor below it to ground.]({{ '/assets/diagrams/workbook-light-logger.svg' | relative_url }})

## Requirements

1. Sample A0 every 100 ms (nominal) on the Arduino. Publish the latest raw count, a moving average over up to eight samples, and a sample sequence number.
2. The host must distinguish a new sample from a repeated read of the same sample. No GPIO read should trigger a new ADC conversion on demand.
3. Establish two calibration readings from the filtered signal: dark and bright. Reject an insufficient or reversed separation (minimum 20 ADC counts). Allow the filter to settle during calibration.
4. Translate the filtered signal to a clamped relative 0–100% quantity. Do not claim calibrated lux: the divider and LDR response are nonlinear.
5. Record ISO-8601 timestamps, sequence, raw, filtered and relative value in CSV. Avoid writing duplicate sample sequence values. Display a simple console bar or equivalent.
6. Collect approximately 30 seconds of data at about four polls per second, then close the file and connection. A connection failure must not silently produce fabricated readings.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| P01 | Shade and illuminate the LDR | Raw counts change in the correct direction |
| P02 | Hold sensor steady, then abruptly change illumination | Filtered count transitions more slowly than raw count; settles near new value |
| P03 | Calibrate with identical or reversed conditions | Clear rejection; no divide-by-zero or misleading percentage |
| P04 | Calibrate correctly; darken, brighten, then exceed either calibration level | Relative value near 0 and 100 at endpoints and clamped outside |
| P05 | Poll faster than the Arduino sample rate in a bench variant | Duplicate sequence values are not logged |
| P06 | Open the CSV in a spreadsheet | Headers, ordered timestamps and valid numeric values; no overwritten previous log |
| P07 | Disconnect while logging | Program reports failure and closes CSV; no synthetic measurements |

## Graduated hints

1. A circular buffer of eight unsigned readings and a 32-bit running sum is enough for a moving average without dynamic allocation. Divide by the number of actual samples until filled.
2. Store raw, filtered and an incrementing sequence in a coherent read-only status reply.
3. Calibrate in Python, where floating-point arithmetic is convenient: linearly interpolate between the two reference counts before clamping.
4. Use a monotonic clock for the duration of an experiment, but a wall clock timestamp for CSV records. Use the Python csv module and write a new file.
5. Polling more slowly than sampling deliberately omits intermediate readings. If every sample is needed, design a bounded buffer and a separate drain protocol.

## Extensions

Graph the CSV using your preferred plotting program, compare filtered and raw traces, or add a local configurable darkness alarm. Record calibration values alongside future experiments.




## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/light-logger/' | relative_url }}).
