#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <geometry_msgs/msg/vector3.h>

#define LED_PIN 2 // 蓝灯心跳引脚

rclc_support_t support;
rcl_node_t node;
rcl_subscription_t subscriber;
rclc_executor_t executor;
geometry_msgs__msg__Vector3 msg;

#define RCCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){while(1){};}}
#define RCSOFTCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){}}

/* --- 底层硬件驱动层 --- */
void bus_servo_control(int id, int value, int time) {
    uint8_t data[11];
    data[0] = 0xff; data[1] = 0xff;
    data[2] = id & 0xff;
    data[3] = 0x07;
    data[4] = 0x03;
    data[5] = 0x2a;
    
    if (value > 4000) value = 4000;
    else if (value < 96) value = 96;
    
    data[6] = (value >> 8) & 0xff;
    data[7] = value & 0xff;
    data[8] = (time >> 8) & 0xff;
    data[9] = time & 0xff;
    data[10] = (~(data[2] + data[3] + data[4] + data[5] + 
                  data[6] + data[7] + data[8] + data[9])) & 0xff;
    Serial2.write(data, 11);
}

/* --- 核心算法映射层 --- */
void subscription_callback(const void * msgin) {
  // 1. 收到数据，蓝灯闪烁 (通信健康指示器)
  digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  
  const geometry_msgs__msg__Vector3 * msg = (const geometry_msgs__msg__Vector3 *)msgin;
  
  // 2. 将 RViz 传来的弧度转为【理论关节角度】(-90° 到 90°)
  float joint1_angle = msg->x * 57.2958;
  float joint2_angle = msg->y * 57.2958;
  float joint3_angle = msg->z * 57.2958;

  // =========================================================================
  // 🛠️ 【预留接口：机械传动函数】 🛠️
  // 导师注：等你机械臂拼好之后，在这里写你的齿轮比/连杆公式！
  // 目前默认为 1:1 直连驱动。
  
  float servo1_angle = joint1_angle; 
  float servo2_angle = joint2_angle; 
  float servo3_angle = joint3_angle; 
  
  // 举个例子：如果以后小臂装了 1:2 的减速齿轮，你只要把上面改成：
  // float servo3_angle = joint3_angle * 2.0; 
  // =========================================================================

  // 3. 将【舵机角度】映射为【底层脉宽】(96~4000)
  // 导师注：如果以后装好发现某个关节转反了，直接把下面对应的 -90 和 90 调换位置即可！
  int val1 = map(servo1_angle, -90, 90, 96, 4000);
  int val2 = map(servo2_angle, -90, 90, 96, 4000);
  int val3 = map(servo3_angle, -90, 90, 96, 4000);

  int time_ms = 90; // 100ms 硬件平滑插补时间，减小机械冲击

  // 4. 下发给舵机控制板 (使用 100ms 进行硬件平滑插补，间隔 2ms 防止丢包)
  bus_servo_control(1, val1, time_ms); delay(2);
  bus_servo_control(2, val2, time_ms); delay(2);
  bus_servo_control(3, val3, time_ms);
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); 

  Serial.begin(115200);
  set_microros_serial_transports(Serial);
  Serial2.begin(115200, SERIAL_8N1, 16, 17); // 舵机专属串口
  delay(2000);

  rcl_allocator_t allocator = rcl_get_default_allocator();
  RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));
  RCCHECK(rclc_node_init_default(&node, "esp32_arm_node", "", &support));
  
  RCCHECK(rclc_subscription_init_default(
    &subscriber, &node, ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Vector3), "servo_cmds"));
    
  RCCHECK(rclc_executor_init(&executor, &support.context, 1, &allocator));
  RCCHECK(rclc_executor_add_subscription(&executor, &subscriber, &msg, &subscription_callback, ON_NEW_DATA));
}

void loop() {
  // 极速自旋接收数据，释放死锁炸弹
  rclc_executor_spin_some(&executor, RCL_MS_TO_NS(10));
  delay(1); 
}