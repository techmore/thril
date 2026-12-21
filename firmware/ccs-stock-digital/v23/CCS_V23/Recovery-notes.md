# CCS V23 reconstruction • 17 December 2026 firmware

Open CCS_V23.ino with its enclosing CCS_V23 folder. This editable reconstruction is for isolated bench review. The original binary remains the preservation copy. The recovered program and the reconstruction both identify themselves as v23 2026-12-17, so keep the source and binary archives separately labeled.

## Build

Target Arduino Nano R4 (arduino:renesas_uno:nanor4), Renesas UNO core 1.6.0. Tested with Servo 1.3.0, Adafruit SH110X 2.1.15, Adafruit GFX Library 2.0.1 and Adafruit BusIO 1.17.4. Wire comes with the board core. The build used native Arm GNU 13.3.1 on Apple Silicon because the supplied Intel compiler could not execute. Arduino CLI reported 64,236 bytes of flash and 7,220 bytes of global RAM. The linker warned about unimplemented newlib OS calls including _read and _write. The sketch uses Arduino Serial. No hardware I/O was tested.

## What was recovered

The full code flash SHA-256 is 7afd5d4acbc5a5b8cd6977f798b7b3770a73821957f87d778caa4ee0b60ffe0c. The application begins at 0x4000. Its version string at 0x13109 has references at 0x4714 and 0x4D44. The 12-entry state dispatch table at 0x4F28 and stage names at 0x12D50 identify the active code. Older strings in unused flash were excluded. [V1](https://github.com/techmore/thril/tree/7b0447e6e8a2167bbc286843bd0258a537afe7b4/firmware/ccs-stock-digital/v1) provided the fixture terminology and baseline pin roles. V23 instructions determined the logic and constants.

| Signal | Recovered behavior |
| --- | --- |
| D7, D8 | Active-low start inputs with pull-ups. Both released for 30 ms to rearm, then both held for 30 ms to start. |
| A0 | HIGH means stock detected. Checked during pin check and again before lever actuation. |
| A2 | Driven HIGH at startup. Physical purpose unknown. |
| A3 | 10-bit ADC. Below 24 is low signal, 24–99 is pin present, 100 or higher is clear. |
| D9 | Servo, 500–2500 µs, 34° home and 135° drive. One degree per 15 ms, with a final interval before completion. |
| D11, D12, D10 | Lever support, stock support, pin placement. Active HIGH. |
| I²C | SH1106G 128×64 at 0x3C. Its 25-byte initialization sequence matches the recovered image. |
| Serial | 9600, ? requests status, D or d toggles diagnostics while the idle service runs. |

The check uses five samples at 20 ms spacing, a second window if clear beam has not been verified, then a final raw check. An out-of-range sample during the check aborts immediately. Recovery after low signal requires hands off and either 10 consecutive clear samples or 25 consecutive pin-present samples. Only the former verifies clear beam. The extension switch is disabled in V23.

Lever support precedes stock support by 1,000 ms. The servo advances, settles for 500 ms, then pin placement lasts 1,500 ms. All three outputs turn off, followed by 600 ms before the servo returns. A start-button release during an active cycle turns off the outputs and requests servo return. A held pair cannot automatically repeat the cycle.

## Verification and limits

The comparison harness executed the recovered Thumb setup (0x5178) and loop (0x4E7C) in Unicorn 2.1.4 against a host build of the reconstructed sketch. Each iteration compared the stage, result, servo command, three output levels, recovery and clear flags, displayed beam class, last pin check, last low value, low count, released-button mask, failed stage, sample count and second-window flag.

- 32,477 matching iterations covered startup with buttons held, a full cycle, repeat inhibition, individual and paired releases in stages 2–10, missing stock, A3 boundaries, recovery, final recheck and millis rollover.
- 620 matching iterations covered servo attachment failure. Together the tests reached all 12 stages. The disabled extension fault was not exercised.
- The tests stub hardware calls and compare state at loop boundaries. They do not validate real timing, brief electrical transitions, OLED rendering, serial text, actuator mechanics or safety. Names, comments, screen layout and formatting were reconstructed. The compiled file differs from the archived binary.

## Before use

Keep the original controller intact. Validate on a spare Nano R4 with actuator power and compressed air isolated. Compare signals and fault behavior with the original using simulated inputs. The logic permits one button to be held before the other, checks stock only before motion, and commands servo return on release. The software alone does not establish two-hand safety. Have the fixture's independent safeguards and stop behavior validated before powered use.
