# Testing & simulation

Codee has no upstream test suite, so this tree adds a layered harness. Nothing
here changes what ships on the device unless you build with `CODEE_SIM`.

```
./check.sh          # host tests + asset/checksum validation (fast, no device)
./check.sh --sim    # the above + build and boot the firmware in QEMU (~2 min)
```

## Layers

| Layer | Command | What it proves |
|---|---|---|
| Host unit tests | `tests/host/run.sh` | `Stats` clamping/decay and `Hysteresis` thresholds behave as intended |
| Tooling tests | `python3 -m unittest discover -s tests/host` | checksum generator, asset-reference checker and JIGTEST parser are correct |
| Asset checks | `tools/asset_refs.py`, `tools/spiffs_checksums.py` | every `S:/...` reference exists and `SPIFFSChecksum.hpp` matches `spiffs_image/` |
| System simulation | `./sim.sh test 45` | the real firmware boots, reaches Intro → Hatch → Pet, starts a mini-game and survives 45 s of synthetic input without panic/reset |
| Hardware self-test | `tools/smoke.py` | the built-in `JigHWTest` (RTC, crystal, USB voltage, 2.5 V ref, SPIFFS checksums, HW rev) passes on a real Codee |

## QEMU system simulation

`./sim.sh` builds a second target in `build-sim/` with `-DCODEE_SIM=ON` and runs
it under Espressif's QEMU fork for ESP32-S3:

```bash
./sim.sh build      # build + merge the 4 MB flash image (assets included)
./sim.sh run 60     # boot and stream the serial console
./sim.sh test 45    # headless assertions, exit code 0/1
./sim.sh clean
```

How it works:

- The build stubs only the peripherals QEMU lacks: ADC (`Battery` reports full),
  I²C (`RTC` reads zeroes, `Time` pins to 2025-01-01), LEDC/PWM (backlight,
  buzzer, LEDs are no-ops), and the ST7735 panel (rendering still runs into the
  128×128 canvas; only the physical flush is dropped).
- eFuse is simulated as PID `0x0006`, rev 2, matching Codee 2.0.
- `Input::scan()` generates deterministic presses (A→B→C→D, 300 ms every
  2.5 s) so the UI walks itself: intro, hatch, pet menu, games.
- The console is routed to UART0 (the shipping firmware uses USB-Serial/JTAG,
  which QEMU does not emulate).
- The flash image is copied before each `test` run, so NVS/hatch state starts
  pristine and runs are repeatable.

Markers in the log (all `[SIM]` or `[SIM] screen:` lines) are what the test
asserts on. Add `SIM_LOG("...")` from `main/src/Util/SimLog.h` when you need
more visibility; it compiles to nothing on hardware.

Limitations: no pixels (add an SDL/QEMU framebuffer if you need visual
regression), no real I²C/ADC values, and timing is emulated rather than
cycle-accurate. Use the hardware JIGTEST for electrical checks.

## Asset changes and the factory test

`JigHWTest` compares a byte-sum of all 334 asset files against
`main/src/JigHWTest/SPIFFSChecksum.hpp`. After adding, removing or editing
anything under `spiffs_image/`, regenerate it:

```bash
tools/spiffs_checksums.py           # check (CI)
tools/spiffs_checksums.py --write   # update
```

Without this, `JIGTEST` fails the SPIFFS stage even though the firmware runs.

## Hardware smoke test

```bash
tools/smoke.py                      # auto-detects /dev/ttyACM*, resets, runs JIGTEST
tools/smoke.py --port /dev/ttyACM0
tools/smoke.py --no-reset           # power-cycle the device yourself
tools/smoke.py --log capture.log    # re-parse a previous capture
```

Exit codes: `0` all tests passed, `1` a test failed or a panic was seen, `2`
JIGTEST could not be triggered (it only listens for 500 ms after reset).

## Flashing a mod

```bash
./build.sh flash /dev/ttyACM0       # normal hardware build
./build.sh merge                    # build/Codee-merged.bin for recovery/sharing
```

Keep the stock [v2.1 release image](https://github.com/CircuitMess/Codee-Firmware/releases/download/v2.1/Codee-v2.1.bin)
handy: `esptool write_flash 0x0 Codee-v2.1.bin` restores a bricked device.

## CI

No CI config is checked in; the pieces are shaped for it. A minimal job:

```yaml
- run: ./check.sh
- run: ./check.sh --sim     # requires ESP-IDF 5.3.1 + qemu-xtensa
```
