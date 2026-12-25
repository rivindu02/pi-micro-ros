"""Subscribe to Pi telemetry and publish /diagnostics at 1 Hz."""
import time

import rclpy
from diagnostic_msgs.msg import DiagnosticArray, DiagnosticStatus, KeyValue
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Temperature
from std_msgs.msg import Float32

from .health import LIMITS, classify


class Monitor(Node):
    def __init__(self):
        super().__init__('health_monitor')
        # Longer than the slowest client rate (0.1 Hz) needs a larger value here.
        self.stale_after = self.declare_parameter('stale_after', 5.0).value
        self.samples = {}  # topic -> (value, local arrival time)
        self.levels = {}
        for topic in LIMITS:
            is_temperature = topic == 'cpu_temperature'
            self.create_subscription(
                Temperature if is_temperature else Float32,
                topic,
                lambda msg, t=topic, f='temperature' if is_temperature else 'data':
                    self.on_sample(t, getattr(msg, f)),
                qos_profile_sensor_data,
            )
        self.pub = self.create_publisher(DiagnosticArray, '/diagnostics', 10)
        self.create_timer(1.0, self.publish)

    def on_sample(self, topic, value):
        self.samples[topic] = (value, time.monotonic())

    def publish(self):
        array = DiagnosticArray()
        array.header.stamp = self.get_clock().now().to_msg()
        now = time.monotonic()
        prefix = self.get_namespace().strip('/')
        for topic, limit in LIMITS.items():
            value, arrived = self.samples.get(topic, (None, None))
            age = None if arrived is None else now - arrived
            level, message = classify(limit, value, age, self.stale_after)
            if self.levels.get(topic) != level:
                self.levels[topic] = level
                self.get_logger().info(f'{topic}: {message}')
            array.status.append(DiagnosticStatus(
                level=bytes([level]),
                name=f'{prefix}: {topic}',
                hardware_id=prefix,
                message=message,
                values=[] if value is None else [KeyValue(key=limit.unit, value=f'{value:.2f}')],
            ))
        self.pub.publish(array)


def main():
    rclpy.init()
    node = Monitor()
    try:
        rclpy.spin(node)
    except (KeyboardInterrupt, ExternalShutdownException):
        pass
    finally:
        node.destroy_node()
        rclpy.try_shutdown()
