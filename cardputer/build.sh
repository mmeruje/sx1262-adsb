#!/bin/sh
# Build the Cardputer ADV receiver with ESP-IDF 5.1.1.
# The app-only binary is also the file Pirata Launcher can install.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
: "${IDF_PATH:?Source the ESP-IDF 5.1.1 export.sh first}"
build="$root/build-cardputer"
mkdir -p "$build"
idf.py -C "$root" -B "$build" \
    -D SDKCONFIG="$build/sdkconfig" \
    -D SDKCONFIG_DEFAULTS="$root/sdkconfig.defaults;$root/sdkconfig.cardputer-adv.defaults" \
    build
printf '\nApp binary for Pirata Launcher: %s\n' "$build/lilygo_adsb.bin"
