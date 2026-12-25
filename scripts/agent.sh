#!/usr/bin/env bash
# Runs the micro-ROS agent. Usage: scripts/agent.sh [bind-ip]   (default 127.0.0.1)
# XRCE-DDS over UDP has no authentication or encryption. Bind to a VPN address
# (for example Tailscale) or a trusted LAN address.
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/common.sh
exec "$engine" run --rm --name micro-ros-agent --network "$net" \
  -p "${1:-127.0.0.1}:8888:8888/udp" \
  docker.io/microros/micro-ros-agent:jazzy udp4 --port 8888
