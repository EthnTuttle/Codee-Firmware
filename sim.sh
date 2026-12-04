#!/usr/bin/env bash
# Codee QEMU simulator + system test runner.
#
#   ./sim.sh build     # build the CODEE_SIM firmware into build-sim/
#   ./sim.sh run [s]   # boot the simulator and stream the serial console
#   ./sim.sh test [s]  # headless system test: boots N seconds, asserts health
#   ./sim.sh clean     # remove build-sim/
#
# The simulation build stubs the peripherals QEMU does not emulate (ADC, I2C,
# LEDC, LCD) and drives synthetic button presses, so the real UI/game code runs
# unmodified apart from those shims.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
export IDF_PATH="${CODEE_IDF_PATH:-$HOME/esp/v5.3.1/esp-idf}"
BUILD="$ROOT/build-sim"
CONFIG="$BUILD/sdkconfig"
DEFAULTS_BASE="$BUILD/sdkconfig.stock"
QEMU="${CODEE_QEMU:-$HOME/.espressif/tools/qemu-xtensa/esp_develop_9.0.0_20240606/qemu/bin/qemu-system-xtensa}"

log() { printf '\033[1;36m[sim]\033[0m %s\n' "$*"; }
die() { printf '\033[1;31m[sim] %s\033[0m\n' "$*" >&2; exit 1; }

qemu_args() {
	local flash="${1:-$BUILD/flash_image.bin}"
	# ESP32-S3 reuses the ESP32-C3 timer model, hence the odd watchdog property.
	QEMU_ARGS=(
		-M esp32s3
		-drive "file=$flash,if=mtd,format=raw"
		-global driver=timer.esp32c3.timg,property=wdt_disable,value=true
		-nographic
	)
}

do_build() {
	[ -f "$IDF_PATH/export.sh" ] || die "ESP-IDF 5.3.1 not found at $IDF_PATH (set CODEE_IDF_PATH)"
	# shellcheck disable=SC1090
	source "$IDF_PATH/export.sh" >/dev/null

	mkdir -p "$BUILD"
	# Keep an untouched copy of the stock config to use as Kconfig defaults.
	[ -f "$DEFAULTS_BASE" ] || cp "$ROOT/sdkconfig" "$DEFAULTS_BASE"

	log "building CODEE_SIM firmware"
	idf.py -B "$BUILD" \
		-D SDKCONFIG="$CONFIG" \
		-D SDKCONFIG_DEFAULTS="$DEFAULTS_BASE;$ROOT/sim/kconfig.defaults" \
		-D CODEE_SIM=ON \
		build

	# Merge into the single 4 MB flash image QEMU wants (includes SPIFFS assets).
	log "merging flash image"
	(
		cd "$BUILD"
		python -m esptool --chip esp32s3 merge_bin \
			--fill-flash-size 4MB --flash_mode dio --flash_freq 80m --flash_size 4MB \
			-o flash_image.bin @flash_args >/dev/null
	)
}

do_run() {
	local seconds="${1:-60}"
	[ -x "$QEMU" ] || die "Espressif QEMU not found at $QEMU (install with: idf.py tools install qemu-xtensa)"
	[ -f "$BUILD/flash_image.bin" ] || die "no flash image; run ./sim.sh build first"
	qemu_args
	log "booting simulator for ${seconds}s"
	timeout "$seconds" "$QEMU" "${QEMU_ARGS[@]}" || true
}

do_test() {
	local seconds="${1:-45}"
	local out="$BUILD/sim-test.log"
	local flash="$BUILD/flash-test.bin"
	[ -x "$QEMU" ] || die "Espressif QEMU not found at $QEMU"
	[ -f "$BUILD/flash_image.bin" ] || die "no flash image; run ./sim.sh build first"
	mkdir -p "$BUILD"
	# Boot from a pristine copy so NVS/hatch state is identical on every run.
	cp "$BUILD/flash_image.bin" "$flash"
	qemu_args "$flash"

	log "running system test (${seconds}s boot, synthetic input)"
	set +e
	timeout "$seconds" "$QEMU" "${QEMU_ARGS[@]}" 2>&1 | tee "$out"
	set -e

	local fail=0
	check() {
		if grep -qE "$1" "$out"; then
			printf '  \033[1;32mPASS\033[0m %s\n' "$2"
		else
			printf '  \033[1;31mFAIL\033[0m %s\n' "$2"
			fail=1
		fi
	}

	echo
	echo "system test results:"
	check "\[SIM\] Codee QEMU simulation boot" "firmware starts"
	check "\[SIM\] init complete"              "init reaches the UI"
	check "\[SIM\] alive t="                   "UI loop still alive (heartbeat)"
	check "\[SIM\] input cycle"                "synthetic input delivered"
	check "\[SIM\] screen: Intro"              "intro screen shown"
	check "\[SIM\] screen: Hatch"              "hatch flow reached"
	check "\[SIM\] screen: Pet"                "pet screen reached"
	check "\[SIM\] game: start"                "a mini-game started"

	if grep -qE "Guru Meditation|panic'ed|abort\(\)|assert failed|Backtrace:|Stack canary|stack overflow" "$out"; then
		printf '  \033[1;31mFAIL\033[0m no panic/assert in log\n'
		fail=1
	else
		printf '  \033[1;32mPASS\033[0m no panic/assert in log\n'
	fi

	if grep -qE "rst:0x(3|4|5|7|8)" "$out"; then
		printf '  \033[1;31mFAIL\033[0m no unexpected reset\n'
		fail=1
	else
		printf '  \033[1;32mPASS\033[0m no unexpected reset\n'
	fi

	if [ "$fail" -ne 0 ]; then
		echo
		die "system test FAILED (full log: $out)"
	fi
	log "system test PASSED (full log: $out)"
}

case "${1:-test}" in
	build) do_build ;;
	run)   do_run "${2:-60}" ;;
	test)  do_build; do_test "${2:-45}" ;;
	clean) rm -rf "$BUILD"; log "removed $BUILD" ;;
	*)     die "usage: $0 [build|run [seconds]|test [seconds]|clean]" ;;
esac
