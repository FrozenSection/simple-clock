#!/bin/sh
# Build and flash the clock over the air via ElegantOTA.
# Usage: scripts/ota.sh [host]   (default: simpleclock.local)
set -e

HOST="${1:-simpleclock.local}"
AUTH="admin:clock1234"
BIN=".pio/build/feather_v2/firmware.bin"

cd "$(dirname "$0")/.."

echo "== building =="
pio run

MD5=$(md5 -q "$BIN")
echo "== uploading to $HOST (md5 $MD5) =="
curl -sf -u "$AUTH" "http://$HOST/ota/start?mode=fr&hash=$MD5" > /dev/null
curl -sf -u "$AUTH" -F "file=@$BIN" "http://$HOST/ota/upload"
echo
echo "== done — clock reboots itself =="
