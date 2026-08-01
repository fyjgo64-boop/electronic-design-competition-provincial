H题 65mm轮循迹 + TM1637计时 + A点停车工程
================================================

一、直接打开

USER\H_TrackCar_Mission_TM1637_65.uvprojx

二、新增接线

TM1637 CLK -> PC4
TM1637 DIO -> PC5
TM1637 GND -> STM32 GND（必须与驱动板、电源共地）
TM1637 5V  -> 稳定的5V降压输出

启动按键：
PE4 -> 按键一端
GND -> 按键另一端
代码使用STM32内部上拉，按下为低电平。

三、工作过程

1. 上电后四轮停止，数码管显示 00:00。
2. 小车放在A点，短按PE4。
3. 按键确认后计时立即开始，小车开始循迹。
4. 行驶大半圈后才允许识别A点，避免把起点横线误判为终点。
5. 靠近一圈终点时降低到45%目标速度。
6. LF04连续识别到A点横线后停车，并冻结总时间。
7. 再按一次PE4，可清零并重新测试。

数码管格式为 SS:CC：
左两位是秒，右两位是百分之一秒，例如 12:34 = 12.34秒。

四、Keil Watch建议

g_mission_status.state
g_mission_status.elapsed_ms
g_mission_status.final_time_ms
g_mission_status.distance_mm
g_mission_status.finish_armed
g_mission_status.finish_pattern_samples
g_mission_status.lf04_active_count
g_speed_fault_mask
g_tm1637_ack_error_count

正常识别A点停车：state = MISSION_FINISHED
编码器故障停车：state = MISSION_FAULT_ENCODER
19.5秒超时停车：state = MISSION_FAULT_TIMEOUT
漏识别横线但里程到达：state = MISSION_FALLBACK_FINISHED

五、首次测试注意

1. 先架空车轮，确认按键、计时、四轮方向和数码管都正常。
2. 再落地低风险测试，并准备随时断开12V电机电源。
3. A点横线识别阈值在 CONTROL\mission_config.h。
4. 当前65mm轮参数和你已确认的1、3号编码器反向均已保留。
5. SPEED_LOAD_PWM_BOOST 已保留为60。

六、可能需要现场微调的参数

MISSION_FINISH_MIN_ACTIVE_SENSORS：
默认3。如果经过A横线时最多只有2个探头同时见黑，再改为2。

MISSION_FINISH_CONFIRM_SAMPLES：
默认4，即连续约40ms。停车太迟可改3；误停车可改5。

MISSION_APPROACH_SPEED_PERCENT：
默认45。停车冲过头可减小；到终点前动力不足可增大。

MISSION_DECEL_START_DISTANCE_MM：
默认5400mm。刹不住可减小，让它更早降速。

重要：自动停车依赖实际场地和LF04安装高度，第一次不要直接高速无人看护测试。
