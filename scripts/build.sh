#!/usr/bin/env bash
# Usage: scripts/build.sh [arm64|amd64]   Output: dist/<arch>/pi_telemetry
set -euo pipefail
cd "$(dirname "$0")/.."
arch=${1:-arm64}
case $arch in
  arm64) triple=aarch64-linux-gnu ;;
  amd64) triple=x86_64-linux-gnu ;;
  *) echo "unknown arch: $arch" >&2; exit 2 ;;
esac
. scripts/common.sh
image=pi-micro-ros:$arch
"$engine" build --target app --build-arg TARGET_TRIPLE=$triple -t "$image" firmware
mkdir -p "dist/$arch"
"$engine" run --rm --entrypoint cat "$image" /app/build/pi_telemetry > "dist/$arch/pi_telemetry"
chmod +x "dist/$arch/pi_telemetry"
file "dist/$arch/pi_telemetry"
