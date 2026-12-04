#!/usr/bin/env python3
"""Hardware smoke test for Codee: trigger the built-in factory self-test.

JigHWTest listens for the literal "JIGTEST" on the console for 500 ms after
boot, then exercises RTC, crystal timing, USB voltage, the 2.5 V reference,
every SPIFFS asset checksum and the hardware revision.

Usage:
    tools/smoke.py                     # auto-detect port, reset, run JIGTEST
    tools/smoke.py --port /dev/ttyACM0
    tools/smoke.py --log captured.log  # parse an existing capture
    tools/smoke.py --no-reset          # device already rebooting

Exit codes: 0 = all tests passed, 1 = a test failed, 2 = could not start it.
"""
import argparse
import glob
import re
import subprocess
import sys
import time

TEST_LINE = re.compile(r"^TEST:(?P<kind>begin|startTest|endTest|passall|fail)(?::(?P<value>.*))?$")
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
PANIC = re.compile(r"Guru Meditation|panic'ed|abort\(\)|assert failed|Stack canary|stack overflow", re.I)


def find_port() -> str | None:
    for pattern in ("/dev/ttyACM*", "/dev/ttyUSB*"):
        ports = sorted(glob.glob(pattern))
        if ports:
            return ports[0]
    return None


def parse(lines: list[str]) -> dict:
    result = {
        "started": False,
        "finished": False,
        "passed": None,
        "failed_test": None,
        "tests": [],          # (name, pass/fail)
        "panic": [],
        "lines": lines,
    }
    current = None
    for line in lines:
        line = ANSI.sub("", line).strip()
        match = TEST_LINE.match(line)
        if match:
            kind, value = match.group("kind"), match.group("value")
            if kind == "begin":
                result["started"] = True
            elif kind == "startTest":
                current = value
            elif kind == "endTest":
                result["tests"].append((current or "?", value == "pass"))
                current = None
            elif kind == "passall":
                result["finished"] = True
                result["passed"] = True
            elif kind == "fail":
                result["finished"] = True
                result["passed"] = False
                result["failed_test"] = value
        if PANIC.search(line):
            result["panic"].append(line)
    return result


def report(result: dict) -> int:
    if not result["started"]:
        print("could not start JIGTEST (no TEST:begin in capture)", file=sys.stderr)
        print("hint: send 'JIGTEST' within 500 ms of reset, or use --no-reset while power-cycling", file=sys.stderr)
        return 2

    print(f"JIGTEST ran {len(result['tests'])} test(s):")
    for name, ok in result["tests"]:
        print(f"  {'PASS' if ok else 'FAIL'}  {name}")

    if result["panic"]:
        print("panic/assert detected:", file=sys.stderr)
        for line in result["panic"][:10]:
            print(f"  {line}", file=sys.stderr)
        return 1

    if result["passed"] is True:
        print("RESULT: PASS")
        return 0

    if result["failed_test"]:
        print(f"RESULT: FAIL at '{result['failed_test']}'")
    else:
        print("RESULT: FAIL (test never completed)")
    return 1


def trigger(port: str, seconds: float, do_reset: bool) -> list[str]:
    import serial  # pyserial, installed with ESP-IDF

    if do_reset:
        # esptool knows the USB-Serial/JTAG reset dance; after hard_reset the
        # application starts immediately.
        subprocess.run(
            [sys.executable, "-m", "esptool", "--port", port,
             "--before", "default_reset", "--after", "hard_reset", "flash_id"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False,
        )

    lines: list[str] = []
    deadline = time.monotonic() + seconds
    buf = b""
    with serial.Serial(port, 115200, timeout=0.05) as ser:
        if do_reset:
            # Belt and braces: also pulse the classic DTR/RTS reset lines.
            ser.setDTR(False)
            ser.setRTS(True)
            time.sleep(0.1)
            ser.setRTS(False)

        next_send = time.monotonic()
        while time.monotonic() < deadline:
            if time.monotonic() >= next_send:
                ser.write(b"JIGTEST")
                ser.flush()
                next_send = time.monotonic() + 0.1
            try:
                chunk = ser.read(512)
            except serial.SerialException:
                break
            if not chunk:
                continue
            buf += chunk
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.decode("utf-8", "replace").rstrip("\r")
                lines.append(line)
                if "TEST:passall" in line or "TEST:fail" in line:
                    return lines
    return lines


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", help="serial port (default: first /dev/ttyACM*)")
    ap.add_argument("--log", help="parse an existing capture instead of the device")
    ap.add_argument("--seconds", type=float, default=12, help="capture window")
    ap.add_argument("--no-reset", action="store_true", help="do not reset the device first")
    ap.add_argument("--verbose", action="store_true", help="echo all serial output")
    args = ap.parse_args()

    if args.log:
        lines = open(args.log, encoding="utf-8", errors="replace").read().splitlines()
        return report(parse(lines))

    port = args.port or find_port()
    if not port:
        print("no serial port found (pass --port)", file=sys.stderr)
        return 2

    print(f"using {port}; sending JIGTEST for {args.seconds:g}s")
    lines = trigger(port, args.seconds, not args.no_reset)
    if args.verbose:
        for line in lines:
            print(line)
    return report(parse(lines))


if __name__ == "__main__":
    sys.exit(main())
