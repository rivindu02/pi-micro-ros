from setuptools import setup

name = 'pi_health_monitor'
setup(
    name=name,
    version='0.1.0',
    packages=[name],
    data_files=[
        ('share/ament_index/resource_index/packages', [f'resource/{name}']),
        (f'share/{name}', ['package.xml']),
        (f'share/{name}/launch', ['launch/monitor.launch.py']),
    ],
    install_requires=['setuptools'],
    maintainer='Rivindu Kumarage',
    maintainer_email='rivindu02@users.noreply.github.com',
    description='Turns micro-ROS telemetry from a Raspberry Pi into ROS 2 diagnostics.',
    license='MIT',
    entry_points={'console_scripts': [f'monitor = {name}.monitor:main']},
)
