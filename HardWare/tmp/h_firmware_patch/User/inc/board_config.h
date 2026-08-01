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
#define DISPLAY_PERIOD_MS                    100U
#define VISION_TIMEOUT_MS                    200U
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
 * Mechanical calibration. 1560 is a safe starting value only:
 * 13 pulse pairs x 4 encoder edges x 30:1 reduction.
 * Replace it with the measured count of one complete wheel revolution.
 */
#define ENCODER_COUNTS_PER_WHEEL_REV         1560L
#define WHEEL_DIAMETER_MM                    65L
#define AB_TARGET_DISTANCE_MM                1520L

/* 100 Hz wheel-speed loop, units are encoder counts per 10 ms. */
#define DRIVE_SPEED_COUNTS_PER_TICK          25
#define DRIVE_START_COUNTS_PER_TICK          12
#define DRIVE_MAX_COUNTS_PER_TICK            34
#define SPEED_FEEDFORWARD_PER_COUNT          10
#define SPEED_KP                             12
#define SPEED_KI_DIVISOR                     8
#define SPEED_INTEGRAL_LIMIT                 2400L
#define LINE_KP_NUMERATOR                    6
#define LINE_KD_NUMERATOR                    2
#define LINE_GAIN_DENOMINATOR                1000
#define LINE_STEER_LIMIT_COUNTS              18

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
 * 0.96-inch 128x64 SSD1306 SPI OLED.
 * D0/SCLK=PC10(SPI3_SCK), D1/MOSI=PC12(SPI3_MOSI),
 * CS=PC11, DC=PD2, RES=PD3.
 */
#define OLED_SPI                             SPI3
#define OLED_SPI_CLK                         RCC_APB1Periph_SPI3
#define OLED_GPIO                            GPIOC
#define OLED_GPIO_CLK                        RCC_AHB1Periph_GPIOC
#define OLED_SCK_PIN                         GPIO_Pin_10
#define OLED_SCK_PIN_SOURCE                  GPIO_PinSource10
#define OLED_MOSI_PIN                        GPIO_Pin_12
#define OLED_MOSI_PIN_SOURCE                 GPIO_PinSource12
#define OLED_CS_PIN                          GPIO_Pin_11
#define OLED_CTRL_GPIO                       GPIOD
#define OLED_CTRL_GPIO_CLK                   RCC_AHB1Periph_GPIOD
#define OLED_DC_PIN                          GPIO_Pin_2
#define OLED_RESET_PIN                       GPIO_Pin_3

/* Four active-low keys: mode, target -, target +, start/emergency stop. */
#define BUTTON_GPIO                          GPIOE
#define BUTTON_GPIO_CLK                      RCC_AHB1Periph_GPIOE
#define BUTTON_MODE_PIN                      GPIO_Pin_2
#define BUTTON_MINUS_PIN                     GPIO_Pin_3
#define BUTTON_PLUS_PIN                      GPIO_Pin_4
#define BUTTON_START_PIN                     GPIO_Pin_5
#define BUTTON_DEBOUNCE_MS                   30U

#endif
