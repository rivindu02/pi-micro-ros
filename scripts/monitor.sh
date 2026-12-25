#!/usr/bin/env bash
# Builds and runs the health monitor in a ROS 2 Jazzy container.
# Arguments replace the default command, e.g. scripts/monitor.sh ros2 topic list
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/common.sh
tty=(); [ -t 0 ] && tty=(-it)
[ $# -gt 0 ] || set -- ros2 launch pi_health_monitor monitor.launch.py
"$engine" build -q -t pi-health-monitor ros2_ws >/dev/null
exec "$engine" run --rm "${tty[@]}" --network "$net" pi-health-monitor "$@"
