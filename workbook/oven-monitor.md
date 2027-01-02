---
title: "8. Oven temperature monitor and range alert"
permalink: /workbook/oven-monitor/
section: workbook
---

Design a practical **oven up-to-temperature and range-alert monitor**. A cook sets a target and permitted temperature band. Initially the oven is expected to be cold: the first arrival at the target is an event, not an out-of-range failure. After that arrival, falling below or above the configured band should raise a distinct range alarm.

[Thermon](https://github.com/topquark22/Thermon) is a partial solution and an excellent starting point: it provides thermocouple acquisition, configurable high/low/range alarms, hysteresis, LCD and optional radio operation, MIN/MAX tracking and PinBridge RPC. The challenge is to integrate those facilities into a complete operating workflow with a persistent local preheat/ready state. Thermon's existing range alarm alone is insufficient: it would consider a cold preheating oven out of range unless deliberately disabled.

This exercise is a **monitor only**, not a thermostat or a safety device. It must never switch oven power, gas, heating elements, or any appliance circuit. Do not rely on the monitor to prevent a fire or to establish food safety.

## Prerequisites and equipment

Review [Autonomous control]({{ '/tutorials/autonomous-control/' | relative_url }}), [Session recovery]({{ '/tutorials/session-recovery/' | relative_url }}), [Remote temperature monitoring]({{ '/tutorials/temperature-monitor/' | relative_url }}) and the [environmental station]({{ '/workbook/environment-station/' | relative_url }}).

Use a Nano, USB cable, 5 V-logic-compatible MAX31855 K-type thermocouple breakout (verify the specific module's supply and logic ratings), an oven-rated K-type probe and lead assembly, two LEDs with separate 330 Ω resistors, breadboard and jumpers. Install PinBridge, TinyCBOR-Embedded and [MAX31855Lite](https://github.com/topquark22/MAX31855Lite). If it is not indexed, use its documented ZIP installation. For an existing Thermon-compatible build, consult that project's current pin assignments, dependencies and hardware instructions rather than combining unrelated wiring schemes.

In the simple standalone variant, wire with USB disconnected:

| Module or indicator | Nano pin |
|---|---|
| MAX31855 SCK | D7 |
| MAX31855 CS | D8 |
| MAX31855 SO | D12 |
| Module GND/supply | Common GND / module-rated regulated supply |
| Range alarm LED | D3 through 330 Ω resistor to LED anode, cathode to GND |
| Sensor fault LED | D4 through 330 Ω resistor to LED anode, cathode to GND |
| Up-to-temperature indicator | Onboard L LED (D13) |

Do not apply 5 V to a bare MAX31855 IC. The probe and entire exposed lead must be rated for the intended oven temperatures; keep the converter, Arduino, cable connector and breadboard outside the hot enclosure. Do not route a lead where it could be crushed, contact heating elements or compromise the oven door seal. Use the oven and probe only in accordance with their manufacturers' instructions. Test first using simulated readings and an ambient bench setup; actual oven operation is optional and must remain supervised.


![Oven phase model. Any armed phase can be disarmed; sensor validity is independent and gates the indicators. On the first target crossing the sample is immediately checked for a possible high alarm.]({{ '/assets/diagrams/workbook-oven-monitor.svg' | relative_url }})

## Functional requirements

| Feature | Specification |
|---|---|
| Idle | Power-on/reset starts idle; no remembered arm command is automatically replayed |
| Arm | Explicitly configure target, lower/upper inclusive bounds, and hysteresis atomically; require lower ≤ target ≤ upper and enough room for hysteresis on both sides |
| Preheating | No low-range alarm while heating below target; first valid reading at or above target latches ready |
| Ready | Local up-to-temperature indicator remains visible until disarmed, except when data is invalid; host announces first observed ready state |
| Monitoring | Below lower or above upper triggers range alarm; low clears at lower + hysteresis, high clears at upper − hysteresis; a jump directly to the opposite side changes the alarm reason |
| Fault | Report module-reported sensor faults or stale data as invalid; show a distinct fault indication; suppress temperature and range/ready indications based on invalid data, but retain progress through preheat or monitoring |
| Sampling | Sample locally, respect the converter's conversion time, and retain minimum/maximum of valid samples since arming |
| Units | Define a canonical integer representation (Celsius centidegrees is compatible with Thermon); convert absolute temperatures and hysteresis differences correctly in the host |
| Host | Read current configuration and status, indicate stale or invalid data, and recover a read-only session without blindly repeating arm/disarm or assuming state survived reset |
| Disarm | Explicitly enter idle and clear active ready/range indications; do not control the appliance |

The fault indication is not certified. A module or probe can fail in a way that produces plausible readings, and neither a fault mask nor a recent timestamp establishes correct installation.

## Acceptance tests

Use **synthetic measurements first**; these tests specify state transitions, not a requirement to heat or cool an actual oven. For the synthetic trace set target 175 °C, lower 165 °C, upper 190 °C, hysteresis 2 °C. Readings are quantized to 0.25 °C when using MAX31855Lite.

| ID | Input or procedure | Expected result |
|---|---|---|
| O01 | Power up; read status | Idle; no ready/range alert |
| O02 | Arm; feed 25, 174.75 °C | Preheating; no low-range alarm |
| O03 | Feed 175 °C | Ready latches once; in-range |
| O04 | Feed 164.75, 166, 167 °C | Low alert, retained, then clears at lower+hysteresis |
| O05 | Feed 190.25, 189, 188 °C | High alert, retained, then clears at upper−hysteresis |
| O06 | Jump from below 165 directly above 190, and vice versa | Alarm reason changes to opposite side, remains active |
| O07 | Simulate open probe, then valid 175 °C | Fault indication, no claimed current temperature; ready state preserved and range reevaluated |
| O08 | Withhold acquisition for more than the freshness budget | Fault indication, age continues increasing; no current valid temperature |
| O09 | Query min/max after O02–O08 | Only valid measurements contribute; extreme invalid data not substituted |
| O10 | Attempt lower > target, target > upper, or excessive hysteresis | Reject configuration; no partial change or new arm |
| O11 | Close host during preheat; continue injecting valid samples, then reconnect without resetting | Local transition and alarm still operate; read actual configuration/state |
| O12 | Reset during monitoring; reconnect | Idle; no automatic arm or restoration; new explicit decision required |
| O13 | Enter target 347 °F, limits 329/374 °F and hysteresis 3.6 °F | Device stores 17500, 16500, 19000 and 200 centidegrees Celsius respectively |
| O14 | Disarm during range alarm | Idle, range/ready indications off; no appliance command |

## Graduated hints

1. Write the phase transition table before implementing any hardware. Separate an explicit disarmed state from preheating and ready monitoring. A temperature below the lower bound has different meanings in those two phases.
2. Keep a latched ready state once the target is reached. Use strict outside-band comparisons and inclusive hysteresis clear points; evaluate jumps to the opposite extreme before applying the existing latch.
3. A sensor fault is orthogonal to progress: remember which phase you were in, suppress stale claims and reevaluate on a valid sample. Track the most recent successful sample timestamp, not merely the latest attempt.
4. Store canonical centidegrees Celsius; the MAX31855Lite result in signed quarter-degrees multiplies by 25 in 32-bit arithmetic. Fahrenheit absolute values subtract 32 before scaling; differences do not.
5. Design a small `arm` write, `disarm` write and read-only status/config/history methods. Keep replies small enough for PinBridge packet limits. Validate before any mutation.
6. A Python coordinator that switches an ordinary Thermon alarm from preheat threshold to outside-range on detecting target is worth prototyping, but fails the autonomous requirement if the host disappears before the transition. Extend the local firmware or implement the full local state machine in a separate sketch. Do not assume a reconnect preserves configured alarm enablement, because Thermon starts with its alarm disabled after reset.

## Extensions

Add a separate acknowledgement indication, a host chart with an event log, a configurable dwell time before declaring ready, or optional LCD/radio input with stale-frame detection. A radio version must validate freshness and fail distinctly when remote readings stop. Reuse Thermon's tested measurement and alarm components where appropriate.

### OvenMon: portable, persistent workflow monitor (advanced)

Extend the project into a headless instrument that can be configured over USB, disconnected from the computer and powered independently in the kitchen, with temperature and alert status reported over radio to a compatible receiver in the study. OvenMon is a planned example in the Thermon repository; follow its [implementation plan](https://github.com/topquark22/Thermon/blob/features/ovenmon/design/OVENMON_PLAN.md). The original exercise and reference solution remain the starting point.

- Reuse Thermon's acquisition, alarm, history and radio components through a shared Arduino library, without requiring an LCD.
- Store a bounded collection of versioned alert/workflow configurations in EEPROM. Create a revision, explicitly activate it by revision number, and support rollback. Validate stored data and protect the previous active revision against interrupted writes.
- Define a declarative workflow on the Python host and compile it into a compact local state machine: preheating until the first valid reading reaches the target, then monitoring the permitted range with hysteresis. The Arduino must execute the transition without a connected computer.
- For this extension only, restore the explicitly activated configuration after power-up and restart its workflow from the initial state. An already-hot oven may immediately advance to monitoring after the first valid sample. Do not restore transient temperature, extrema or alarm state. With no valid active configuration, remain idle. The base exercise's reset-to-idle requirements (O01 and O12) are unchanged.
- Report workflow phase, readiness, alert reason and sensor/communication faults to the study-side receiver; keep ordinary Thermo55 temperature polling compatible. Temperature-only packets cannot convey the workflow state.

Additional acceptance tests (use synthetic readings and bench testing first):

| ID | Input or procedure | Expected result |
|---|---|---|
| OX01 | Create two revisions, activate one, disconnect USB and power-cycle | Selected revision restores and monitoring starts locally without the host |
| OX02 | During battery-powered preheat, feed the target followed by low/high excursions | Ready event, then range alerts and hysteresis recovery appear at the receiver |
| OX03 | Interrupt a configuration write or supply invalid stored data | No partial revision is accepted; previous valid activation is preserved where possible, otherwise remain idle with a diagnostic |
| OX04 | Activate the earlier revision and restart | Earlier configuration restores; runtime state starts afresh |
| OX05 | Interrupt sensor or radio communication | Fault or stale status is distinguishable from normal monitoring; recovery does not silently change the active revision |

Hints: keep the EEPROM format version distinct from user configuration revision IDs. Persist configuration rather than every state transition; validate the compiled workflow again on the device. Measure flash, SRAM, EEPROM usage and battery endurance. Use a suitable portable supply and keep all electronics and batteries outside the oven.

The extension is under development; the reference solution below implements the base exercise, not the persistent OvenMon variant.


## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/oven-monitor/' | relative_url }}).
