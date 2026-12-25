"""End-to-end check. Exits non-zero when a step times out.

Usage: probe.py <namespace> <topic,topic,...>
"""
import sys
import time

import rclpy
from diagnostic_msgs.msg import DiagnosticArray
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Temperature
from std_msgs.msg import Float32

ns, required = sys.argv[1], set(sys.argv[2].split(','))
rclpy.init()
node = rclpy.create_node('probe')
arrivals, last, diagnostics = {}, {}, {}


def on_sample(topic, value):
    arrivals.setdefault(topic, []).append(time.monotonic())
    last[topic] = value


for name in ('cpu_temperature', 'cpu_usage', 'memory_usage', 'wifi_signal'):
    is_temperature = name == 'cpu_temperature'
    node.create_subscription(
        Temperature if is_temperature else Float32, f'/{ns}/{name}',
        lambda m, n=name, f='temperature' if is_temperature else 'data': on_sample(n, getattr(m, f)),
        qos_profile_sensor_data)
node.create_subscription(
    DiagnosticArray, '/diagnostics',
    lambda m: diagnostics.update({s.name: s for s in m.status}), 10)
rate_pub = node.create_publisher(Float32, f'/{ns}/set_rate', 10)


def wait(what, condition, timeout=20.0):
    end = time.monotonic() + timeout
    while not condition():
        if time.monotonic() > end:
            sys.exit(f'FAIL {what}')
        rclpy.spin_once(node, timeout_sec=0.1)
    print(f'ok   {what}', flush=True)


def measure(seconds=4.0):
    arrivals.clear()
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        rclpy.spin_once(node, timeout_sec=0.05)
    t = arrivals.get('memory_usage', [])
    return (len(t) - 1) / (t[-1] - t[0]) if len(t) > 1 else 0.0


def set_rate(hz):
    wait('client subscribes to set_rate', lambda: rate_pub.get_subscription_count() > 0)
    rate_pub.publish(Float32(data=hz))
    measure(1.5)  # Settle. Keep spinning, or queued samples distort the next measurement.
    measured = measure()
    if abs(measured - hz) > 0.2 * hz:
        sys.exit(f'FAIL rate {hz} Hz, measured {measured:.2f} Hz')
    print(f'ok   rate {hz} Hz, measured {measured:.2f} Hz', flush=True)


wait('telemetry on ' + ', '.join(sorted(required)), lambda: required <= last.keys())
print('     ' + ', '.join(f'{k}={v:.1f}' for k, v in sorted(last.items())))
wait('diagnostics are fresh',
     lambda: all((s := diagnostics.get(f'{ns}: {t}')) and s.level != b'\x03' for t in required))
set_rate(10.0)
set_rate(1.0)
