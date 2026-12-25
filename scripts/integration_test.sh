#!/usr/bin/env bash
# Runs client, agent and monitor on this machine and checks the full path,
# including recovery after an agent restart.
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/common.sh
port=18888 ns=itest topics=cpu_usage,memory_usage
[ -r /sys/class/thermal/thermal_zone0/temp ] && topics+=,cpu_temperature

log=$(mktemp)
cleanup() {
  [ -n "${client:-}" ] && kill "$client" 2>/dev/null || true
  "$engine" rm -f -t 1 itest-agent itest-monitor >/dev/null 2>&1 || true
  rm -f "$log"
}
trap cleanup EXIT

agent() {
  "$engine" run -d --rm --name itest-agent --network "$net" \
    -p 127.0.0.1:$port:8888/udp docker.io/microros/micro-ros-agent:jazzy udp4 --port 8888 >/dev/null
}
probe() {
  "$engine" run --rm --network "$net" -v "$PWD/test/probe.py:/probe.py:ro" \
    pi-health-monitor python3 /probe.py $ns $topics
}

[ -x dist/amd64/pi_telemetry ] || scripts/build.sh amd64
"$engine" build -q -t pi-health-monitor ros2_ws >/dev/null

echo "== client starts before agent"
dist/amd64/pi_telemetry -a 127.0.0.1 -p $port -n $ns > "$log" 2>&1 & client=$!
"$engine" run -d --rm --name itest-monitor --network "$net" \
  pi-health-monitor ros2 launch pi_health_monitor monitor.launch.py namespace:=$ns >/dev/null
sleep 2
agent
probe

echo "== agent restarts"
"$engine" rm -f -t 1 itest-agent >/dev/null
for _ in $(seq 20); do grep -q 'agent lost' "$log" && break; sleep 1; done
grep -q 'agent lost' "$log" || { cat "$log"; echo "FAIL client did not notice"; exit 1; }
echo "ok   client noticed agent loss"
agent
probe

echo "== client stops cleanly"
kill "$client"; wait "$client"; client=
cat "$log"
echo PASS
