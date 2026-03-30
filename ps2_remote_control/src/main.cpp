#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <geometry_msgs/msg/twist.h>
#include "PS2X_lib.h"
#include <TFT_eSPI.h> 

// --- 硬件引脚定义 ---
#define PS2_DAT 19  
#define PS2_CMD 23  
#define PS2_SEL 5  
#define PS2_CLK 18  

PS2X ps2x;
TFT_eSPI tft = TFT_eSPI(); 

rclc_support_t support;
rcl_node_t node;
rcl_publisher_t publisher;
geometry_msgs__msg__Twist msg;      
rcl_timer_t timer;
rclc_executor_t executor;

// 记录上次状态，用于屏幕防闪烁局部刷新
float last_x = 99, last_y = 99, last_z = 99;
int last_btn_state = -1;

#define RCCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){while(1){};}}
#define RCSOFTCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){}}

float process_stick(int raw_value) {
    int centered = raw_value - 128;
    if (abs(centered) < 15) return 0.0; 
    return (float)centered / 128.0; 
}

/* 🎨 核心 UI 引擎：绘制双向动态仪表盘进度条 */
void drawGauge(int y, float value, const char* label, uint16_t color) {
    // 1. 打印带颜色的数值
    tft.setTextColor(color, TFT_BLACK);
    tft.setCursor(5, y);
    tft.printf("%s: %5.2f", label, value);

    // 2. 绘制进度条外框 (中心点145，单侧最大长度80)
    int center_x = 145;
    int max_len = 80;
    int bar_height = 12;
    // 只在第一次画外框，平时不刷外框防闪
    tft.drawRect(center_x - max_len - 1, y, max_len * 2 + 2, bar_height, TFT_DARKGREY);

    // 3. 计算彩色光块的长度
    int fill_len = abs(value * max_len);

    // 4. 清除内部旧图层 (刷黑)
    tft.fillRect(center_x - max_len, y + 1, max_len * 2, bar_height - 2, TFT_BLACK);

    // 5. 渲染彩色光块
    if (value > 0.01) {
        // 正数向右画
        tft.fillRect(center_x, y + 1, fill_len, bar_height - 2, color);
    } else if (value < -0.01) {
        // 负数向左画
        tft.fillRect(center_x - fill_len, y + 1, fill_len, bar_height - 2, color);
    } else {
        // 零位中心标
        tft.fillRect(center_x - 1, y + 1, 3, bar_height - 2, TFT_WHITE);
    }
}

/* 定时器回调：数据处理与 UI 刷新 */
void timer_callback(rcl_timer_t * timer, int64_t last_call_time) {
  if (timer != NULL) {
    ps2x.read_gamepad(false, 0);

    float left_x = process_stick(ps2x.Analog(PSS_LX));
    float left_y = process_stick(ps2x.Analog(PSS_LY));
    float right_y = process_stick(ps2x.Analog(PSS_RY));

    msg.linear.x = -left_y;   
    msg.linear.y = -left_x;   
    msg.linear.z = -right_y;  

    RCSOFTCHECK(rcl_publish(&publisher, &msg, NULL));

    // --- 炫酷动态 UI 刷新 ---
    if (msg.linear.x != last_x || msg.linear.y != last_y || msg.linear.z != last_z) {
        tft.setTextSize(2); // 进度条旁边用大字
        drawGauge(50, msg.linear.x, "X", TFT_GREEN);
        drawGauge(75, msg.linear.y, "Y", TFT_CYAN);
        drawGauge(100, msg.linear.z, "Z", TFT_YELLOW);

        last_x = msg.linear.x; last_y = msg.linear.y; last_z = msg.linear.z;
    }

    // --- 底部按键状态互动反馈 ---
    int current_btn = 0;
    if(ps2x.Button(PSB_TRIANGLE)) current_btn = 1;
    else if(ps2x.Button(PSB_CROSS)) current_btn = 2;
    
    if (current_btn != last_btn_state) {
        tft.setTextSize(1);
        tft.fillRect(0, 120, 240, 15, TFT_BLACK); // 清空底部区域
        if(current_btn == 1) {
            tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
            tft.drawString(">> CMD: START RECORDING", 10, 120);
        } else if(current_btn == 2) {
            tft.setTextColor(TFT_RED, TFT_BLACK);
            tft.drawString(">> CMD: STOP / E-STOP", 10, 120);
        } else {
            tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
            tft.drawString(">> SYSTEM STANDBY", 10, 120);
        }
        last_btn_state = current_btn;
    }
  }
}

void setup() {
  Serial.begin(115200);

  // 1. 初始化屏幕引擎
  tft.init();
  tft.setRotation(1); // 横屏
  tft.fillScreen(TFT_BLACK); 
  
  // 2. 绘制顶级工业状态栏 (Header)
  tft.fillRect(0, 0, 240, 25, tft.color565(30, 30, 30)); // 深灰底色
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(2);
  tft.drawString(" ROS2 EDGE HMI", 5, 5);
  
  // 画一个极其逼真的电池图标
  tft.drawRect(190, 6, 25, 12, TFT_WHITE);
  tft.fillRect(215, 9, 3, 6, TFT_WHITE);
  tft.fillRect(192, 8, 18, 8, TFT_GREEN); // 满电绿条

  // 画一条赛博朋克风的蓝色霓虹分割线
  tft.drawFastHLine(0, 28, 240, TFT_BLUE);
  tft.drawFastHLine(0, 29, 240, TFT_BLUE);

  // 3. 初始化 PS2 硬件
  int error = ps2x.config_gamepad(PS2_CLK, PS2_CMD, PS2_SEL, PS2_DAT, false, false);
  tft.setTextSize(1);
  if(error == 0) {
      tft.setTextColor(TFT_GREEN);
      tft.drawString("[SYS] PS2 RF LINK OK", 5, 35);
  } else {
      tft.setTextColor(TFT_RED);
      tft.drawString("[SYS] PS2 HARDWARE ERR", 5, 35);
  }

  // 4. 初始化 micro-ROS
  set_microros_serial_transports(Serial);
  delay(1000);

  rcl_allocator_t allocator = rcl_get_default_allocator();
  RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));
  RCCHECK(rclc_node_init_default(&node, "ps2_hmi_node", "", &support));
  RCCHECK(rclc_publisher_init_default(
    &publisher, &node, ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist), "/cmd_vel"));

  RCCHECK(rclc_timer_init_default(&timer, &support, RCL_MS_TO_NS(50), timer_callback));
  RCCHECK(rclc_executor_init(&executor, &support.context, 1, &allocator));
  RCCHECK(rclc_executor_add_timer(&executor, &timer));
}

void loop() {
  RCSOFTCHECK(rclc_executor_spin_some(&executor, RCL_MS_TO_NS(10)));
  delay(10);
}