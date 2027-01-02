---
title: "6. Environmental monitoring station"
permalink: /workbook/environment-station/
section: workbook
---

Build a small environmental monitoring station with a light sensor, ambient temperature sensor and configurable local alarms. Python records time-stamped measurements; the Nano samples independently and decides whether either alarm is active.

## Prerequisites and equipment

Review [Analog input]({{ '/tutorials/analog-pwm/' | relative_url }}), [Remote temperature monitor]({{ '/tutorials/temperature-monitor/' | relative_url }}) and [Light logger]({{ '/workbook/light-logger/' | relative_url }}).

Use a Nano, USB cable, TMP36 temperature sensor with verified package pinout, photoresistor, 10 kΩ resistor, two LEDs, two 330 Ω resistors, breadboard and jumpers. Disconnect USB power while wiring.

| Signal | Nano connection |
|---|---|
| TMP36 supply, ground, output (check exact package pinout) | 5V, GND, A0 |
| LDR divider (as in exercise 3) | LDR to 5V, junction A1, 10 kΩ to GND |
| Hot indicator | D3 through 330 Ω and LED to GND |
| Dark indicator | D4 through 330 Ω and LED to GND |

Use only the Nano's regulated low-voltage supply. The analog temperature is an estimate using the default nominal 5 V reference; the light signal is a count, not lux. This is an ambient bench demonstration, not a fire, health or safety alarm.


![Two sensors feed local sampling and independent indicators; Python configures and records coherent snapshots.]({{ '/assets/diagrams/workbook-environment-station.svg' | relative_url }})

## Requirements

1. Sample both ADC channels locally at a configurable interval from 250–5000 ms, default 500 ms. Report a coherent snapshot containing temperature in tenths of degrees Celsius, light count 0–1023 and an increasing sequence number.
2. Provide a local hot alarm that activates at or above a configured temperature and clears at or below 2 °C below that limit. Provide a local dark alarm activating at or below a configured count and clearing at or above 20 counts more.
3. Validate configuration atomically: interval range as above, temperature limit 10–50 °C, dark threshold 0–1003 counts. New thresholds take effect on the next measurement.
4. Show the configured interval and limits, plus independent alarm flags and sample age. Do not assume analog disconnection is detectable by raw ADC counts; identify this limitation in the design.
5. Log new samples to CSV with UTC timestamp and both alarm states. If polling misses samples, make gaps in sequence observable. If data becomes stale or the session fails, do not substitute fabricated readings.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| S01 | Compare temperature at room conditions and change light level | Plausible approximate temperature and responsive light count |
| S02 | Adjust hot limit near ambient and gently warm/cool sensor | Hot indicator activates at limit and clears at limit minus 2 °C |
| S03 | Adjust dark threshold, shade then illuminate LDR | Dark activates at threshold, clears at threshold plus 20 counts |
| S04 | Cause both alarms | Both indicators can be active independently |
| S05 | Configure 1000 ms, then try invalid interval or threshold | New interval observed in sequence; invalid request leaves settings unchanged |
| S06 | Poll faster than sample interval | CSV logs each observed sequence only once |
| S07 | Keep Nano powered but close Python | Local sampling and indicators continue; reset restores defaults |
| S08 | Interrupt the serial link while logging | Host reports failure; no synthetic replacement or duplicate history |

## Graduated hints

1. Reserve one function to take a snapshot and evaluate both alarms. Keep serial handlers short.
2. Use the nominal reference conversion from tutorial 11; use signed integer arithmetic for temperature and unsigned for ADC counts.
3. Define two independent hysteresis latches. The clear thresholds must fit the physical sensor value range.
4. Split read-only status from configuration and validate all request fields before committing any setting.
5. Sample age is elapsed milliseconds since the ADC readings. It does not prove the sensors are correctly attached. Document what the station can and cannot detect.

## Extensions

Add a calibrated digital humidity sensor, per-channel validity, rolling min/max or a plot of simultaneous temperature and light. For a real environmental instrument choose calibrated sensors and verify uncertainty and electrical failure modes.


## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/environment-station/' | relative_url }}).
