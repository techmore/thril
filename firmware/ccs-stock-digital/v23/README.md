# CCS digital stock fixture V23

The Arduino Nano R4 identified its firmware as `v23 2026-12-17`. Two full code flash reads on December 21, 2026 matched byte for byte.

- Open [CCS_V23.ino](CCS_V23/CCS_V23.ino) in Arduino IDE. Keep it in the CCS_V23 folder.
- See [recovery notes](CCS_V23/Recovery-notes.md) for dependencies, pin assignments, sequencing and verification limits.
- Download the [editable reconstruction and tests](CCS_V23-source-and-tests.zip) or the [original code flash archive](Nano-R4-V23-2026-12-17.zip).
- Run the [offline comparison](tests/README.md) with the included firmware image. All 33,097 simulated iterations matched on the 16 compared values.
- Run `shasum -a 256 -c SHA256SUMS` from this directory to verify the files.

**Keep the original controller intact.** The editable source was reconstructed from the binary and V1. It compiled and passed simulated checks. Physical operation remains unverified. Use a spare controller and isolated bench setup for validation.

The [full image](Nano-R4-code-flash.bin) includes the bootloader. Never upload it as a sketch. The [application region](V23-application-region.bin) includes unused space. Neither file includes separate data flash or configuration. See [recovery record](Recovery.txt).
