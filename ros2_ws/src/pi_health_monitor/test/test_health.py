import math

import pytest
from pi_health_monitor.health import ERROR, LIMITS, OK, STALE, WARN, classify


@pytest.mark.parametrize('topic,value,level', [
    ('cpu_temperature', 45.0, OK),
    ('cpu_temperature', 70.0, WARN),
    ('cpu_temperature', 80.0, ERROR),
    ('wifi_signal', -50.0, OK),
    ('wifi_signal', -75.0, WARN),
    ('wifi_signal', -85.0, ERROR),
    ('cpu_usage', math.nan, ERROR),
])
def test_levels(topic, value, level):
    assert classify(LIMITS[topic], value, 0.5, 5.0)[0] == level


def test_stale():
    limit = LIMITS['cpu_usage']
    assert classify(limit, None, None, 5.0) == (STALE, 'no data')
    assert classify(limit, 10.0, 5.1, 5.0)[0] == STALE
