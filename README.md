# Codee Firmware

# Building

To build the Codee base firmware, you'll need the ESP-IDF. You can find the getting started
guide [here](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/). The
production firmware is built using IDF version 5.3.1.

Clone all submodules from the project root

```shell
git submodule update --init --recursive
```

### LovyanGFX patching

Contained in the repository is [LovyanGFX.patch](LovyanGFX.patch).
Apply it onto the cloned LovyanGFX submodule:

```shell
cd components/LovyanGFX
git apply ../../LovyanGFX.patch
```

After patching, in the root directory of the project:

**To build the firmware** run ```idf.py build```

**To upload the firmware to the device** run ```idf.py -p <PORT> flash```. Replace `<PORT>` with
the port Codee is attached to, for ex. ```COM6``` or ```/dev/ttyACM0```.

### Merging a single binary file

After building (or flashing) the firmware, you can merge the resulting files into a single
binary file. This is useful for sharing a build or flashing it directly onto the board.

The necessary tool for this is [esptool](https://github.com/espressif/esptool), which comes
preinstalled with ESP-IDF

From the project root go into your build folder (usually just /build):

```shell
cd build
esptool --chip esp32s3 merge_bin -o Codee.bin --flash_mode dio --flash_freq 80m --flash_size 4MB --fill-flash-size 4MB 0x0 bootloader/bootloader.bin 0x20000 Codee-Firmware.bin 0x10000 partition_table/partition-table.bin 0x11a000 storage.bin
```

# Restoring the stock firmware

To restore the stock firmware, you can download the prebuilt binary on
the [releases page](https://github.com/CircuitMess/Codee-Firmware/releases) of this repository
and flash it manually using esptool:

```shell
esptool write_flash 0x0 Codee-Firmware.bin
```

Alternatively, you can also do so using [CircuitBlocks](https://code.circuitmess.com/) by
logging in, clicking the "Restore Firmware" button in the top-right corner, and following the
on-screen instructions.

# Testing & simulation

This tree adds a layered harness so changes can be checked without guessing. Full details,
including what each layer can and cannot catch, are in [TESTING.md](TESTING.md).

### Fast checks (no device required)

Run the host unit tests, tooling tests and asset validation:

```shell
./check.sh
```

This covers `Stats` clamping/decay, `Hysteresis` thresholds, the SPIFFS checksum table, and
every `S:/...` asset reference. It takes a couple of seconds and is the right pre-commit gate.

### QEMU system simulation

Boot the real firmware under Espressif's ESP32-S3 QEMU, with the UI driving itself through
synthetic button presses:

```shell
./sim.sh build       # build the CODEE_SIM target into build-sim/
./sim.sh test 45     # headless assertions, exit code 0/1
./sim.sh run 60      # boot and stream the serial console
./sim.sh clean
```

`./check.sh --sim` runs the fast checks and the 45-second system test in one go. The simulated
firmware reaches Intro → Hatch → Pet and starts a mini-game; the test fails on any panic,
assert, stack overflow or unexpected reset.

The simulation build (`-DCODEE_SIM=ON`) stubs only what QEMU does not emulate: ADC/battery,
I²C/RTC, LEDC/PWM and the ST7735 panel. Rendering still runs into the real 128×128 canvas, but
frames are not displayed. eFuse reports PID `0x0006`/rev 2, and the console is routed to UART0
because the shipping firmware logs over USB-Serial/JTAG.

### Hardware self-test

Every Codee ships with the factory test (`JigHWTest`). It can be triggered over the USB console
by sending `JIGTEST` within 500 ms of reset, and checks the RTC, crystal timing, USB voltage,
2.5 V reference, all SPIFFS asset checksums and the hardware revision:

```shell
tools/smoke.py                    # auto-detects the port, resets, runs JIGTEST
tools/smoke.py --port /dev/ttyACM0
tools/smoke.py --log capture.log  # re-parse an existing capture
```

Exit codes: `0` pass, `1` failure or panic, `2` JIGTEST could not be triggered.

### Changing assets

`JigHWTest` compares a byte-sum of every file in `spiffs_image/` against
`main/src/JigHWTest/SPIFFSChecksum.hpp`. After adding, removing or editing an asset, regenerate
the table or the SPIFFS stage of JIGTEST will fail:

```shell
tools/spiffs_checksums.py --write
```

`./check.sh` verifies the table is in sync and fails if it is stale.

### Building and flashing

`./build.sh` wraps the ESP-IDF 5.3.1 environment:

```shell
./build.sh build                 # idf.py build
./build.sh flash /dev/ttyACM0    # idf.py -p <PORT> flash
./build.sh monitor /dev/ttyACM0  # serial console
./build.sh merge                 # build/Codee-merged.bin (4 MB, flash at 0x0)
```

The prebuilt stock image can still be restored with
`esptool write_flash 0x0 Codee-v2.1.bin` from the [releases page](https://github.com/CircuitMess/Codee-Firmware/releases).
