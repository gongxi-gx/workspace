import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist, Vector3

class ArmTeleopNode(Node):
    def __init__(self):
        super().__init__('arm_teleop_node')
        
        # 1. 订阅遥控器的摇杆意图 (20Hz)
        self.subscription = self.create_subscription(
            Twist, '/cmd_vel', self.joy_callback, 10)
            
        # 2. 发布给机械臂的物理执行命令 (控制频率与插补匹配)
        self.publisher = self.create_publisher(Vector3, '/servo_cmds', 10)
        
        # 3. 机械臂的当前姿态 (以弧度为单位，初始假设在中间位置)
        # 假设 0.0 是机械臂垂直向上的初始姿态
        self.joint1_rad = 0.0  # 底座
        self.joint2_rad = 0.0  # 大臂
        self.joint3_rad = 0.0  # 小臂
        
        # 摇杆灵敏度（每次推到底，关节转动的最大速度）
        self.speed = 0.05 
        
        self.get_logger().info('🕹️ 中枢神经已启动！挖掘机模式就绪，请推动摇杆！')

    def joy_callback(self, msg):
        # 读取摇杆传来的数据 (-1.0 到 1.0 之间)
        x_intent = msg.linear.x  # 左摇杆上下
        y_intent = msg.linear.y  # 左摇杆左右
        z_intent = msg.linear.z  # 右摇杆上下
        
        # --- 核心映射逻辑 (类似大疆无人机/挖掘机的操作手感) ---
        # 左摇杆左右 -> 控制底座旋转 (Joint 1)
        self.joint1_rad += y_intent * self.speed
        
        # 左摇杆上下 -> 控制大臂俯仰 (Joint 2)
        self.joint2_rad += x_intent * self.speed
        
        # 右摇杆上下 -> 控制小臂俯仰 (Joint 3)
        self.joint3_rad += z_intent * self.speed
        
        # ⚠️ 软件限位保护：防止机械臂自己撞自己 (-1.57rad 到 1.57rad，即 -90度到90度)
        self.joint1_rad = max(-1.57, min(1.57, self.joint1_rad))
        self.joint2_rad = max(-1.57, min(1.57, self.joint2_rad))
        self.joint3_rad = max(-1.57, min(1.57, self.joint3_rad))

        # 打包成机械臂能听懂的 Vector3 并发射
        out_msg = Vector3()
        out_msg.x = self.joint1_rad
        out_msg.y = self.joint2_rad
        out_msg.z = self.joint3_rad
        
        self.publisher.publish(out_msg)

def main():
    rclpy.init()
    node = ArmTeleopNode()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()