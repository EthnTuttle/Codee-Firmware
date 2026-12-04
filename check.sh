#!/usr/bin/env bash
# One-shot verification for Codee: host tests, tooling checks and (optionally)
# the QEMU system test.
#
#   ./check.sh          # fast: unit tests + asset/checksum validation
#   ./check.sh --sim    # also build and boot the firmware in QEMU (~1-2 min)
set -euo pipefail
cd "$(dirname "$0")"

run() { printf '\n\033[1;35m== %s ==\033[0m\n' "$*"; "$@"; }

run tests/host/run.sh
run python3 -m unittest discover -s tests/host -p 'test_*.py' -v
run tools/spiffs_checksums.py
run tools/asset_refs.py

if [ "${1:-}" = "--sim" ]; then
	run ./sim.sh test 45
fi

printf '\n\033[1;32mAll checks passed.\033[0m\n'
