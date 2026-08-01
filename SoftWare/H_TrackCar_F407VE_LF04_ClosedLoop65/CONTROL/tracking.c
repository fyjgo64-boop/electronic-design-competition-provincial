#include "tracking.h"
#include "lf04.h"
#include "motor.h"

static int16_t s_last_error = 0;//存储上一次循迹的黑线偏移 error，用来算微分 D（误差变化快慢）。每次跑完更新，下一轮拿来做差分。
static uint16_t s_lost_cycles = 0;//记录连续多少个周期完全没检测到黑线。用来判断：是暂时脱线，还是彻底丢线需要停车。

static int16_t Tracking_Clamp(int32_t value, int16_t minimum, int16_t maximum)//把数值强制限制在 [minimum, maximum] 区间，防止 PWM、修正值超限。
{
    if (value > maximum) return maximum;
    if (value < minimum) return minimum;
    return (int16_t)value;
}

static int16_t Tracking_Abs(int16_t value)//求数字绝对值，只看误差大小、不管左右方向。
{
    return (value >= 0) ? value : (int16_t)(-value);
}

void Tracking_Init(void)//循迹所有状态复位，上电初始化调用一次。
{
    s_last_error = 0;//清空上一轮误差；
    s_lost_cycles = 0;//清空丢线计数；
    Motor_StopAll();//上电电机静止。
}

void Tracking_Stop(void)//小车四轮停止
{
    Motor_StopAll();
}

void Tracking_Update(void)//无入参，无返回值。每一轮完整流程：读传感器 → 分 4 种场景处理 → 算 PD → 计算左右 PWM → 控制电机。
{
    LF04_Data_t sensor;
    int16_t base_pwm;
    int16_t correction;
    int16_t derivative;
    int16_t left_pwm;
    int16_t right_pwm;
    int32_t correction_calc;

    sensor = LF04_Read();

    /* No detector sees black: search in the direction last observed. */
    if (sensor.active_count == 0)
    {
        if (s_lost_cycles < TRACK_LOST_STOP_CYCLES)
        {
            s_lost_cycles++;
        }
        else
        {
            Motor_StopAll();
            return;
        }

        if (s_last_error > 0)
        {
            Motor_SetSideSpeeds(-TRACK_SEARCH_PWM, TRACK_SEARCH_PWM);
        }
        else if (s_last_error < 0)
        {
            Motor_SetSideSpeeds(TRACK_SEARCH_PWM, -TRACK_SEARCH_PWM);
        }
        else
        {
            Motor_SetSideSpeeds(TRACK_SEARCH_PWM, TRACK_SEARCH_PWM);
        }
        return;
    }

    s_lost_cycles = 0;

    /* All four detectors see black: cross/finish line; pass it slowly and straight. */
    if (sensor.active_count == 4)
    {
        Motor_SetSideSpeeds(TRACK_CROSS_PWM, TRACK_CROSS_PWM);
        s_last_error = 0;
        return;
    }

    derivative = (int16_t)(sensor.error - s_last_error);
    correction_calc = ((int32_t)TRACK_KP_NUM * sensor.error) / TRACK_KP_DEN;
    correction_calc += ((int32_t)TRACK_KD_NUM * derivative) / TRACK_KD_DEN;
    correction = Tracking_Clamp(correction_calc,
                                -TRACK_CORRECTION_MAX,
                                TRACK_CORRECTION_MAX);

    /* Slow down as the detected line moves farther from the center. */
    base_pwm = (int16_t)(TRACK_BASE_PWM - Tracking_Abs(sensor.error) / 2);
    if (base_pwm < TRACK_MIN_BASE_PWM)
    {
        base_pwm = TRACK_MIN_BASE_PWM;
    }

    left_pwm = Tracking_Clamp((int32_t)base_pwm - correction,
                              -TRACK_OUTPUT_MAX, TRACK_OUTPUT_MAX);
    right_pwm = Tracking_Clamp((int32_t)base_pwm + correction,
                               -TRACK_OUTPUT_MAX, TRACK_OUTPUT_MAX);

    Motor_SetSideSpeeds(left_pwm, right_pwm);
    s_last_error = sensor.error;
}
