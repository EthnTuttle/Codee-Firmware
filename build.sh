#!/usr/bin/env bash
# Local helper: build Codee firmware with the pinned ESP-IDF 5.3.1.
# Usage: ./build.sh [flash|monitor|merge]
set -euo pipefail

export IDF_PATH="$HOME/esp/v5.3.1/esp-idf"
source "$IDF_PATH/export.sh" >/dev/null

cd "$(dirname "$0")"

case "${1:-build}" in
  build)   idf.py build ;;
  flash)   idf.py -p "${2:-/dev/ttyACM0}" flash ;;
  monitor) idf.py -p "${2:-/dev/ttyACM0}" monitor ;;
  merge)
    idf.py build
    cd build
    python -m esptool --chip esp32s3 merge_bin -o Codee-merged.bin \
      --flash_mode dio --flash_freq 80m --flash_size 4MB --fill-flash-size 4MB \
      0x0 bootloader/bootloader.bin \
      0x10000 partition_table/partition-table.bin \
      0x20000 Codee-Firmware.bin \
      0x11a000 storage.bin
    echo "Merged image: $(pwd)/Codee-merged.bin"
    ;;
  *) echo "usage: $0 [build|flash [port]|monitor [port]|merge]" >&2; exit 1 ;;
esac
