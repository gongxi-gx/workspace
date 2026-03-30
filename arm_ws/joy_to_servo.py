import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist, TwistStamped

class JoyToServoBridge(Node):
    def __init__(self):
        super().__init__('joy_to_servo_bridge')
        
        # 1. 订阅你手里的 ESP32 遥控器发出的数据
        self.subscription = self.create_subscription(
            Twist, 
            '/cmd_vel', 
            self.cmd_callback, 
            10)
            
        # 2. 发布给 MoveIt Servo 要求的标准时间戳话题
        self.publisher = self.create_publisher(
            TwistStamped, 
            '/servo_node/delta_twist_cmds', 
            10)
            
        self.get_logger().info("🌉 遥控器中枢桥接已启动！正在将 /cmd_vel 转换为 MoveIt Servo 信号...")

    def cmd_callback(self, msg):
        # 创建带时间戳的标准消息
        servo_msg = TwistStamped()
        
        # 打上当前极其精确的 ROS 2 时间戳
        servo_msg.header.stamp = self.get_clock().now().to_msg()
        servo_msg.header.frame_id = "base_link" # 参考坐标系
        
        # 将摇杆的意图映射为末端夹爪的空间移动速度
        # 这里的系数 (0.1) 是控制机械臂移动快慢的灵敏度，可随时调！
        servo_msg.twist.linear.x = msg.linear.x * 0.1 
        servo_msg.twist.linear.y = msg.linear.y * 0.1
        servo_msg.twist.linear.z = msg.linear.z * 0.1
        
        # 姿态保持不变 (遥控器目前只控平移)
        servo_msg.twist.angular.x = 0.0
        servo_msg.twist.angular.y = 0.0
        servo_msg.twist.angular.z = 0.0
        
        self.publisher.publish(servo_msg)

def main(args=None):
    rclpy.init(args=args)
    node = JoyToServoBridge()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()