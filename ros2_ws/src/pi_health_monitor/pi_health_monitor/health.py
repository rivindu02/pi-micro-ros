"""Threshold and staleness rules. No ROS imports, so tests need no ROS install."""
import math
from dataclasses import dataclass

# Same values as diagnostic_msgs/DiagnosticStatus.
OK, WARN, ERROR, STALE = 0, 1, 2, 3


@dataclass(frozen=True)
class Limit:
    unit: str
    warn: float
    error: float
    low_is_bad: bool = False


LIMITS = {
    # A Pi 4 starts to throttle at 80 C.
    'cpu_temperature': Limit('C', 70.0, 80.0),
    'cpu_usage': Limit('%', 85.0, 97.0),
    'memory_usage': Limit('%', 80.0, 95.0),
    'wifi_signal': Limit('dBm', -70.0, -80.0, low_is_bad=True),
}


def classify(limit, value, age, stale_after):
    """Return (level, message). `value` and `age` are None before the first sample."""
    if value is None or age is None:
        return STALE, 'no data'
    if age > stale_after:
        return STALE, f'last sample {age:.1f} s ago'
    if not math.isfinite(value):
        return ERROR, 'invalid value'
    sign = -1 if limit.low_is_bad else 1
    if sign * value >= sign * limit.error:
        level, word = ERROR, 'critical'
    elif sign * value >= sign * limit.warn:
        level, word = WARN, 'high' if sign > 0 else 'weak'
    else:
        level, word = OK, 'ok'
    return level, f'{word}: {value:.1f} {limit.unit}'
