from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('namespace', default_value='rvk_pi'),
        Node(
            package='pi_health_monitor',
            executable='monitor',
            namespace=LaunchConfiguration('namespace'),
            output='screen',
        ),
    ])
