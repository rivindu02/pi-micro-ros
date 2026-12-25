#!/usr/bin/env bash
# Installs the client on the Pi as a systemd user service. Needs no root on the Pi.
# Usage: scripts/deploy.sh <ssh-host> <agent-ip> [namespace]
set -euo pipefail
cd "$(dirname "$0")/.."
host=${1:?ssh host} agent=${2:?agent ip} ns=${3:-rvk_pi}
[[ $agent =~ ^[0-9.]+$ && $ns =~ ^[a-z][a-z0-9_]*$ ]] || { echo "bad agent ip or namespace" >&2; exit 2; }
[ -x dist/arm64/pi_telemetry ] || scripts/build.sh arm64
ssh "$host" 'mkdir -p ~/.local/bin ~/.config/systemd/user; systemctl --user stop pi-telemetry 2>/dev/null || true'
scp -q dist/arm64/pi_telemetry "$host:.local/bin/"
scp -q deploy/pi-telemetry.service "$host:.config/systemd/user/"
ssh "$host" "printf 'AGENT_IP=$agent\nAGENT_PORT=8888\nNAMESPACE=$ns\n' > ~/.config/pi-telemetry.env
  systemctl --user daemon-reload
  systemctl --user enable --now pi-telemetry
  systemctl --user --no-pager status pi-telemetry | head -5"
