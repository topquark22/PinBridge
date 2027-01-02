---
title: "2. Electronic combination lock"
permalink: /workbook/combination-lock/
section: workbook
---

Build a **demonstration combination lock** using two digital push buttons and an LED representing an unlocked state. This is a finite-state-machine exercise, not a security device. Do not attach it to a door, lock, relay, access-control system or anything that protects people or property.

## Prerequisites and equipment

Review [object state]({{ '/tutorials/object-state/' | relative_url }}) and [debounce]({{ '/tutorials/debounced-switch/' | relative_url }}). Install GPIOUtils. Use a classic Nano, USB cable, two normally open push buttons and a breadboard. With power disconnected, connect button A between D2 and GND and button B between D3 and GND. Both inputs use INPUT_PULLUP. Use the onboard L LED for the unlocked indicator.


![Lock demonstration state machine with timed unlocked and lockout modes.]({{ '/assets/diagrams/workbook-combination-lock.svg' | relative_url }})

## Requirements

- The combination consists of exactly four A/B symbols. Store a demonstration combination locally; the default is ABBA.
- Accept a debounced press only once. Require both buttons to be released before another symbol; reject an ambiguous overlapping input rather than counting two symbols.
- Compare after four symbols. On success, light the LED for three seconds and then relock automatically. On failure, clear the attempt and increment a consecutive-failure count.
- After three failed attempts, ignore inputs for ten seconds, then relock and reset the count. A successful attempt also resets the failure count.
- Let the host set a new four-symbol combination only while locked and with no partial input. Reject invalid encodings and changes during unlock or lockout.
- Expose status (mode, number of symbols accepted, number of failures), not the stored combination. Local operation must continue without a connected host.

PinBridge's serial interface does not authenticate this combination; anyone with authorized access to the bench controller may change the demo value. The configuration is volatile. No actual credential should be used in this exercise.

## Acceptance tests

| ID | Procedure | Expected result |
|---|---|---|
| L01 | Enter A, B, B, A, releasing between presses | LED on for about three seconds then off; failures zero |
| L02 | Hold A for two seconds or overlap A and B in one press | At most one accepted symbol; ambiguous two-button input does not add both |
| L03 | Enter three incorrect four-symbol attempts | Lockout for ten seconds; LED off; inputs during lockout ignored |
| L04 | Wait for lockout to end; enter correct sequence | Unlocks; failure count cleared |
| L05 | Start entering a sequence and request combination change; try outside 0–15 | Rejected; existing combination retained |
| L06 | While locked and empty, set BAAA and enter it | Unlock; original ABBA no longer unlocks |
| L07 | Close the host while keeping power; unlock again | Timed relock operates independently; physical reset restores default |

## Graduated hints

1. Encode A as 0 and B as 1. A four-symbol sequence fits into four bits; a separate length prevents leading zeros being lost.
2. A single local state machine can own all outputs. A release gate prevents held switches from contributing multiple symbols.
3. To reject overlap reliably, wait for both releases before committing a candidate, and discard it if both have been pressed during that gesture.
4. Separate the unlocked deadline from the lockout deadline or use one mode-specific elapsed timer. Do not delay inside the loop.
5. Make remote configuration validate all fields and the current local state before modifying the combination.

## Extensions

Add a timeout that clears a partially entered sequence; implement a distinct lockout indicator. Explain why authentication, physical security and power-loss behavior would need an entirely different design for a real lock.




## Reference solution

Try the acceptance tests with your own implementation first. When you are ready to compare approaches, see the [separate reference solution]({{ '/workbook/solutions/combination-lock/' | relative_url }}).
