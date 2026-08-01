#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "stm32f4xx.h"

/*
 * Board assumptions
 * -----------------
 * MCU: STM32F407VET6, LQFP100
 * HSE: 8 MHz crystal
 * SYSCLK: 168 MHz
 * Logic voltage: 3.3 V
 */

#define BOARD_HSE_HZ                         8000000U
#define MOTOR_PWM_HZ                         20000U
#define MOTOR_COMMAND_MAX                    1000
#define SERVO_PWM_HZ                         50U
#define SERVO_MIN_PULSE_US                   500U
#define SERVO_CENTER_PULSE_US                1500U
#define SERVO_MAX_PULSE_US                   2500U
#define MAIXCAM2_BAUDRATE                    115200U
#define HWT101_BAUDRATE                      9600U

/* Scheduler and link supervision. */
#define CONTROL_PERIOD_MS                    10U
#define DISPLAY_PERIOD_MS                    10U
#define VISION_TIMEOUT_MS                    200U
#define HWT101_TIMEOUT_MS                    300U
#define LINE_LOST_FAULT_MS                   1000U

/* Change to 0 if the LF04 outputs logic high on the detected line. */
#define LF04_ACTIVE_LOW                      1U

/* Change a sign to -1 when one encoder count direction is reversed. */
#define ENCODER1_DIRECTION_SIGN              1
#define ENCODER2_DIRECTION_SIGN              1
#define ENCODER3_DIRECTION_SIGN              1
#define ENCODER4_DIRECTION_SIGN              1

/*
 * Change a motor sign instead of swapping the H-bridge GPIO definitions.
 * Logical positive means forward motion for every wheel.
 */
#define MOTOR1_COMMAND_SIGN                  1
#define MOTOR2_COMMAND_SIGN                  1
#define MOTOR3_COMMAND_SIGN                  1
#define MOTOR4_COMMAND_SIGN                  1

/*
 * MG513X GMR: 500 PPR at the motor shaft, TIM encoder mode x4,
 * 1:28 gearbox => 500 x 4 x 28 = 56000 counts/output revolution.
 * Verify this value by turning one wheel exactly one revolution.
 */
#define MG513X_GMR_PPR                       500L
#define MG513X_GEAR_RATIO                    28L
#define ENCODER_QUADRATURE_FACTOR            4L
#define ENCODER_COUNTS_PER_WHEEL_REV         \
    (MG513X_GMR_PPR * MG513X_GEAR_RATIO * ENCODER_QUADRATURE_FACTOR)
#define WHEEL_DIAMETER_MM                    65L
#define AB_TARGET_DISTANCE_MM                1520L

/* 100 Hz wheel-speed loop, units are encoder counts per 10 ms. */
#define DRIVE_SPEED_COUNTS_PER_TICK          900
#define DRIVE_START_COUNTS_PER_TICK          430
#define DRIVE_MAX_COUNTS_PER_TICK            1500
#define SPEED_FEEDFORWARD_NUMERATOR          5
#define SPEED_FEEDFORWARD_DENOMINATOR        18
#define SPEED_KP_NUMERATOR                   1
#define SPEED_KP_DENOMINATOR                 3
#define SPEED_KI_DIVISOR                     288
#define SPEED_INTEGRAL_LIMIT                 86400L

/*
 * LF04 supplies the desired heading; HWT101 yaw and gyro-Z form the
 * outer attitude loop.  Its output is the left/right wheel-speed
 * difference consumed by the four independent speed PI loops.
 */
#define HWT101_YAW_DIRECTION_SIGN            1
#define LINE_HEADING_DIRECTION_SIGN          1
#define ATTITUDE_STEER_DIRECTION_SIGN        1
#define LINE_HEADING_KP_NUMERATOR            6
#define LINE_HEADING_KD_NUMERATOR            1
#define LINE_HEADING_GAIN_DENOMINATOR        10
#define LINE_HEADING_MAX_CDEG                2000
#define ATTITUDE_HEADING_KP_NUMERATOR        4
#define ATTITUDE_HEADING_KP_DENOMINATOR      1
#define ATTITUDE_YAW_RATE_MAX_CDPS           8000
#define ATTITUDE_RATE_FF_DIVISOR             21
#define ATTITUDE_RATE_KP_DIVISOR             50
#define ATTITUDE_RATE_KI_DIVISOR             60000L
#define ATTITUDE_RATE_INTEGRAL_LIMIT         3000000L
#define ATTITUDE_STEER_LIMIT_COUNTS          600

/* Ball-position controller. Position is expressed in 0.01 cm internally. */
#define BALL_SERVO_DIRECTION_SIGN            1
#define BALL_KP_US_PER_CM                    45
#define BALL_KI_US_PER_CM_S                  6
#define BALL_KD_US_PER_CM_S                  8
#define BALL_SERVO_MAX_OFFSET_US             350
#define BALL_SERVO_SLEW_US_PER_TICK          14
#define BALL_INTEGRAL_LIMIT_CC_MS            250000L
#define BALL_MIN_CONFIDENCE_PERCENT          30U
#define BALL_STABLE_ERROR_CC                 55
#define BALL_STABLE_VELOCITY_CCPS            80

/* Motor PWM: TIM1 CH1..CH4 on PE9, PE11, PE13, PE14. */
#define MOTOR_PWM_GPIO                       GPIOE
#define MOTOR_PWM_GPIO_CLK                   RCC_AHB1Periph_GPIOE

/* Motor direction GPIOs. */
#define MOTOR1_DIR_GPIO                      GPIOB
#define MOTOR1_DIR_GPIO_CLK                  RCC_AHB1Periph_GPIOB
#define MOTOR1_DIR_A_PIN                     GPIO_Pin_12
#define MOTOR1_DIR_B_PIN                     GPIO_Pin_13

#define MOTOR2_DIR_GPIO                      GPIOB
#define MOTOR2_DIR_GPIO_CLK                  RCC_AHB1Periph_GPIOB
#define MOTOR2_DIR_A_PIN                     GPIO_Pin_14
#define MOTOR2_DIR_B_PIN                     GPIO_Pin_15

#define MOTOR3_DIR_GPIO                      GPIOD
#define MOTOR3_DIR_GPIO_CLK                  RCC_AHB1Periph_GPIOD
#define MOTOR3_DIR_A_PIN                     GPIO_Pin_8
#define MOTOR3_DIR_B_PIN                     GPIO_Pin_9

#define MOTOR4_DIR_GPIO                      GPIOD
#define MOTOR4_DIR_GPIO_CLK                  RCC_AHB1Periph_GPIOD
#define MOTOR4_DIR_A_PIN                     GPIO_Pin_10
#define MOTOR4_DIR_B_PIN                     GPIO_Pin_11

/* Servo: TIM8_CH4, PC9. */
#define SERVO_GPIO                           GPIOC
#define SERVO_GPIO_CLK                       RCC_AHB1Periph_GPIOC
#define SERVO_PIN                            GPIO_Pin_9
#define SERVO_PIN_SOURCE                     GPIO_PinSource9

/* USART1 <-> MaixCAM2: PA9 TX, PA10 RX. */
#define MAIXCAM_UART                         USART1
#define MAIXCAM_TX_PIN                       GPIO_Pin_9
#define MAIXCAM_RX_PIN                       GPIO_Pin_10

/* USART2 <-> HWT101TTL: PA2 TX, PA3 RX. */
#define HWT101_UART                          USART2
#define HWT101_TX_PIN                        GPIO_Pin_2
#define HWT101_RX_PIN                        GPIO_Pin_3

/* LF04 left to right: PB6, PB7, PB8, PB9. */
#define LF04_GPIO                            GPIOB
#define LF04_GPIO_CLK                        RCC_AHB1Periph_GPIOB
#define LF04_PIN_MASK                        (GPIO_Pin_6 | GPIO_Pin_7 | \
                                             GPIO_Pin_8 | GPIO_Pin_9)

/*
 * OpenMV LCD Shield Rev 2 / ST7735R.
 * SPI3 is transmit-only: PC10=SCK and PC12=MOSI.  PC11, PC8, PD2 and
 * PD3 are ordinary push-pull control outputs.  Power the shield at 3.3 V.
 */
#define OPENMV_LCD_SPI                       SPI3
#define OPENMV_LCD_SPI_CLK                   RCC_APB1Periph_SPI3
#define OPENMV_LCD_SPI_GPIO                  GPIOC
#define OPENMV_LCD_SPI_GPIO_CLK              RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_SCK_PIN                   GPIO_Pin_10
#define OPENMV_LCD_SCK_PIN_SOURCE            GPIO_PinSource10
#define OPENMV_LCD_MOSI_PIN                  GPIO_Pin_12
#define OPENMV_LCD_MOSI_PIN_SOURCE           GPIO_PinSource12

#define OPENMV_LCD_CS_GPIO                   GPIOC
#define OPENMV_LCD_CS_GPIO_CLK               RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_CS_PIN                    GPIO_Pin_11
#define OPENMV_LCD_BL_GPIO                   GPIOC
#define OPENMV_LCD_BL_GPIO_CLK               RCC_AHB1Periph_GPIOC
#define OPENMV_LCD_BL_PIN                    GPIO_Pin_8

#define OPENMV_LCD_CTRL_GPIO                 GPIOD
#define OPENMV_LCD_CTRL_GPIO_CLK             RCC_AHB1Periph_GPIOD
#define OPENMV_LCD_DC_PIN                    GPIO_Pin_2
#define OPENMV_LCD_RST_PIN                   GPIO_Pin_3

/* Four active-low keys: mode, target -, target +, start/emergency stop. */
#define BUTTON_GPIO                          GPIOE
#define BUTTON_GPIO_CLK                      RCC_AHB1Periph_GPIOE
#define BUTTON_MODE_PIN                      GPIO_Pin_2
#define BUTTON_MINUS_PIN                     GPIO_Pin_3
#define BUTTON_PLUS_PIN                      GPIO_Pin_5
#define BUTTON_START_PIN                     GPIO_Pin_4
#define BUTTON_DEBOUNCE_MS                   30U

#endif
