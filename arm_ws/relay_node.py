import rclpy
from rclpy.node import Node
from sensor_msgs.msg import JointState
from geometry_msgs.msg import Vector3
import time

class RelayNode(Node):
    def __init__(self):
        super().__init__('joint_relay_node')
        self.subscription = self.create_subscription(JointState, '/joint_states', self.listener_callback, 10)
        self.publisher = self.create_publisher(Vector3, '/servo_cmds', 10)
        self.last_pub_time = time.time()

    def listener_callback(self, msg):
        current_time = time.time()
        # ⚠️ 提速：每 0.04 秒 (25Hz) 下发一次坐标点
        if current_time - self.last_pub_time < 0.04:
            return
        self.last_pub_time = current_time

        try:
            idx1 = msg.name.index('joint1')
            idx2 = msg.name.index('joint2')
            idx3 = msg.name.index('joint3')

            out_msg = Vector3()
            out_msg.x = float(msg.position[idx1])
            out_msg.y = float(msg.position[idx2])
            out_msg.z = float(msg.position[idx3])
            self.publisher.publish(out_msg)
        except ValueError:
            pass

def main():
    rclpy.init()
    node = RelayNode()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()

if __name__ == '__main__':
    main()
