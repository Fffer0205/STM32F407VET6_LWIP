/**
 * @file     BoardLed.h
 * @brief    板载 8 颗 LED（LED4~LED11）驱动
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     通过 PCA9555PW 的 IO1_0~IO1_7 控制，低电平点亮：
 *           ONBOARD_+3V3 -> LED -> 2k 电阻 -> IO1_x
 *           LED 编号与引脚对应：LED4=IO1_0(bit0) ... LED11=IO1_7(bit7)
 *           模块内缓存当前 LED 逻辑状态，每次写操作通过软件 I2C 发出，阻塞。
 */

#ifndef _BOARD_LED_H_
#define _BOARD_LED_H_

#include <stdint.h>

/** @brief 板载 LED 数量 @note 合法索引为 0 ~ BOARD_LED_COUNT-1，越界返回 PCA9555_ERR_PARAM */
#define BOARD_LED_COUNT         8U

/** @brief LED 索引 0~7，对应 LED4~LED11 / IO1_0~IO1_7 */
#define BOARD_LED_LED4          0U
#define BOARD_LED_LED5          1U
#define BOARD_LED_LED6          2U
#define BOARD_LED_LED7          3U
#define BOARD_LED_LED8          4U
#define BOARD_LED_LED9          5U
#define BOARD_LED_LED10         6U
#define BOARD_LED_LED11         7U

/**
 * @brief  初始化 PCA9555 并熄灭全部板载 LED
 * @return 0 成功；负值为 I2C 通信错误码
 * @warning 会初始化软件 I2C 并占用 PB6/PB7，调用前确认这两个引脚未被其它功能使用
 */
int board_led_init(void);

/**
 * @brief  按位掩码控制 LED
 * @param  mask   bit=1 点亮，bit=0 熄灭，bit0 对应 LED4，bit7 对应 LED11
 * @return 0 成功；负值为 I2C 通信错误码
 * @note   写失败时内部状态缓存保持不变
 */
int board_led_set_mask(uint8_t mask);

/**
 * @brief  点亮单个 LED
 * @param  index  LED 索引，取值 0 ~ BOARD_LED_COUNT-1（对应 BOARD_LED_LED4 ~ BOARD_LED_LED11）
 * @return 0 成功；PCA9555_ERR_PARAM 索引越界；负值为 I2C 通信错误码
 */
int board_led_on(uint8_t index);

/**
 * @brief  熄灭单个 LED
 * @param  index  LED 索引，取值 0 ~ BOARD_LED_COUNT-1（对应 BOARD_LED_LED4 ~ BOARD_LED_LED11）
 * @return 0 成功；PCA9555_ERR_PARAM 索引越界；负值为 I2C 通信错误码
 */
int board_led_off(uint8_t index);

/**
 * @brief  翻转单个 LED
 * @param  index  LED 索引，取值 0 ~ BOARD_LED_COUNT-1（对应 BOARD_LED_LED4 ~ BOARD_LED_LED11）
 * @return 0 成功；PCA9555_ERR_PARAM 索引越界；负值为 I2C 通信错误码
 */
int board_led_toggle(uint8_t index);

/**
 * @brief  点亮全部 LED
 * @return 0 成功；负值为 I2C 通信错误码
 */
int board_led_all_on(void);

/**
 * @brief  熄灭全部 LED
 * @return 0 成功；负值为 I2C 通信错误码
 */
int board_led_all_off(void);

/**
 * @brief  获取当前 LED 状态掩码
 * @return 当前逻辑状态掩码，bit=1 表示点亮
 */
uint8_t board_led_get_mask(void);

#endif /* _BOARD_LED_H_ */
