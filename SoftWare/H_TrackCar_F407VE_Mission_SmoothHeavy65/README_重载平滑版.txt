H题四轮循迹车——65mm重载平滑版
================================

工程入口：USER\H_TrackCar_Mission_SmoothHeavy65.uvprojx

本版目的
--------
1. 保留原工程，不覆盖已经能运行的版本。
2. 适配65mm轮和增加载荷后的底盘。
3. 减少LF04四路数字传感器误差跳变造成的方向突变。
4. 提高直线目标速度、重载起步能力和目标速度响应。

主要参数
--------
直线目标：700 count/10ms，理论约0.46m/s。
弯道最低基础目标：450 count/10ms。
最大速度目标：900 count/10ms。
速度目标斜坡：40 count/10ms。
PWM最大值：850。
重载PWM补偿：100。

调试时建议加入Keil Watch
-------------------------
g_tracking_state.mode
g_tracking_state.raw_error
g_tracking_state.filtered_error
g_tracking_state.left_target
g_tracking_state.right_target
g_tracking_state.lost_cycles
g_speed_fault_mask
g_speed_control_state[0].measured_speed
g_speed_control_state[1].measured_speed
g_speed_control_state[2].measured_speed
g_speed_control_state[3].measured_speed
g_speed_control_state[0].pwm_output
g_speed_control_state[1].pwm_output
g_speed_control_state[2].pwm_output
g_speed_control_state[3].pwm_output

安全测试顺序
------------
1. 第一次烧录后先架空四轮，检查四轮前进方向、编码器正负和故障掩码。
2. 再落地短距离测试10至15秒；停机检查电机与驱动板温度。
3. 先测试直线，再测试连续弯道，不要直接长时间满场运行。
4. 如果pwm_output长时间接近850而实测速度仍明显低于目标，优先减重、检查
   轮胎摩擦/轴承/电池电压，不要继续无上限增加PWM。

机械注意事项
------------
上层载荷尽量降低并靠近车体中心；线束固定，不能拖地或碰轮；确认四轮均匀
着地且可自由转动。重心和机械阻力会直接影响循迹表现，软件无法完全补偿。
