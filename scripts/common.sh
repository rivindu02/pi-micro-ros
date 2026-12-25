# Sourced by the other scripts.
engine=${ENGINE:-$(command -v podman || command -v docker)}
# ROS 2 nodes share a private container network. DDS discovery stays off the LAN,
# and it does not depend on the host firewall. Only the agent UDP port is published.
net=pi-micro-ros
"$engine" network inspect "$net" >/dev/null 2>&1 || "$engine" network create "$net" >/dev/null
