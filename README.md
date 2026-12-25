# pi-micro-ros

A Raspberry Pi 4 publishes its health to ROS 2 through micro-ROS. ROS 2 turns
the readings into standard diagnostics and can change the sample rate at
runtime.

The Pi does not need ROS 2, Docker or root. It runs one C program,
cross-compiled on a laptop.

```mermaid
flowchart LR
  subgraph Pi[Raspberry Pi 4]
    S["/proc, /sys"] --> C["pi_telemetry<br>C, rclc"]
  end
  subgraph Laptop[Laptop, private container network]
    A[micro-ROS agent] <-->|DDS| M["pi_health_monitor<br>rclpy"]
    M --> D["/diagnostics"]
  end
  C <-->|"XRCE-DDS, UDP 8888"| A
```

## Interface

The default namespace is `/rvk_pi`.

| Topic | Type | Direction | Notes |
|---|---|---|---|
| `cpu_temperature` | `sensor_msgs/Temperature` | from Pi | °C, stamped with the Pi clock |
| `cpu_usage` | `std_msgs/Float32` | from Pi | %, average since the last sample |
| `memory_usage` | `std_msgs/Float32` | from Pi | % |
| `wifi_signal` | `std_msgs/Float32` | from Pi | dBm, only when Wi-Fi is up |
| `set_rate` | `std_msgs/Float32` | to Pi | Hz, clamped to 0.1 to 20 |
| `/diagnostics` | `diagnostic_msgs/DiagnosticArray` | from monitor | OK, WARN, ERROR or STALE per metric |

Telemetry is best effort. Subscribe with sensor-data QoS.

## Run

You need Podman or Docker on the laptop, and SSH access to a 64-bit Pi.

```sh
scripts/build.sh arm64                       # cross-compile; the first build takes several minutes
scripts/agent.sh <laptop-ip>                 # terminal 1
scripts/monitor.sh                           # terminal 2
scripts/deploy.sh <ssh-host> <laptop-ip>     # installs a systemd user service on the Pi
```

Read a topic and change the rate:

```sh
scripts/monitor.sh ros2 topic echo /rvk_pi/cpu_temperature --qos-profile sensor_data
scripts/monitor.sh ros2 topic pub --once /rvk_pi/set_rate std_msgs/msg/Float32 "{data: 5.0}"
```

A systemd user service stops at logout unless lingering is enabled for that
user (`loginctl enable-linger`).

## Design notes

- **Reconnection.** The client pings the agent every 2 s. If the agent
  disappears, the client frees its session and waits. The last requested rate
  survives the reconnect.
- **Staleness.** The monitor uses local arrival time, so a wrong Pi clock
  cannot hide a dead link. Metrics turn STALE after 5 s (`stale_after`).
  Increase this for rates below about 0.3 Hz.
- **Network.** XRCE-DDS over UDP has no authentication or encryption. Bind the
  agent to a VPN address such as Tailscale. DDS traffic stays inside the
  container network.
- **Shared Pi.** The service is limited to 10% of one CPU core, because the
  same Pi can run other services. The unit also sets a 32 MB memory limit, but
  it has no effect where the kernel memory controller is off, as on the test
  Pi. Measured use there: about 2 MB of memory (RSS) and 1.3% CPU, averaged
  over a run that included 10 Hz sampling.

## Tests

```sh
scripts/integration_test.sh
```

This runs an x86 build of the client with a real agent and monitor. It checks
telemetry, diagnostics, rate changes (within 20%) and recovery after an agent
restart. Unit tests for the `/proc` parsers and the threshold rules run during
the container builds.

## Status

Checked on 2026-12-25:

- Unit tests and the integration test pass on an x86 laptop.
- The service runs on a Raspberry Pi 4 (Debian 13) and reaches the laptop
  agent over Tailscale. All four metrics arrive, requested rates of 10 Hz and
  1 Hz measured 10.00 Hz and 1.00 Hz, and the client reconnects after an agent
  restart.
- After a Pi reboot the service starts and reconnects without an SSH login.
  Lingering is off there; a local login session on the Pi starts the service.

## Limits

- `micro_ros_setup` is pinned to a commit, but it fetches other micro-ROS
  repositories by branch, so builds are not fully reproducible.
- IPv4 only.

## License

MIT
