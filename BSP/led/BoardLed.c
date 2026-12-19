/**
 * @file     BoardLed.c
 * @brief    板载 8 颗 LED（LED4~LED11）驱动实现
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     逻辑状态与引脚电平相反（低电平点亮），由 write_led_mask 统一取反后下发
 */

#include "BoardLed.h"
#include "pca9555.h"

/** @brief 当前 LED 状态缓存 @note bit=1 表示点亮（逻辑值，非引脚电平） */
static uint8_t s_led_mask = 0U;

/**
 * @brief  把逻辑状态掩码写入 PCA9555 端口 1
 * @param  mask  逻辑状态掩码，bit=1 点亮
 * @return 0 成功；负值为 I2C 通信错误码
 * @note   引脚低电平点亮，因此下发时按位取反；写失败时不更新 s_led_mask，
 *         避免缓存与硬件实际状态不一致
 */
static int write_led_mask(uint8_t mask)
{
    int ret = pca9555_write_port(PCA9555_PORT1, (uint8_t)~mask);
    if (ret == PCA9555_OK) {
        s_led_mask = mask;
    }
    return ret;
}

/** @brief 初始化 PCA9555 并熄灭全部板载 LED */
int board_led_init(void)
{
    int ret = pca9555_init();

    if (ret == PCA9555_OK) {
        s_led_mask = 0U;
    }
    return ret;
}

/** @brief 按位掩码控制 LED */
int board_led_set_mask(uint8_t mask)
{
    return write_led_mask(mask);
}

/** @brief 点亮单个 LED */
int board_led_on(uint8_t index)
{
    if (index >= BOARD_LED_COUNT) {
        return PCA9555_ERR_PARAM;
    }
    return write_led_mask((uint8_t)(s_led_mask | (1U << index)));
}

/** @brief 熄灭单个 LED */
int board_led_off(uint8_t index)
{
    if (index >= BOARD_LED_COUNT) {
        return PCA9555_ERR_PARAM;
    }
    return write_led_mask((uint8_t)(s_led_mask & ~(1U << index)));
}

/** @brief 翻转单个 LED */
int board_led_toggle(uint8_t index)
{
    if (index >= BOARD_LED_COUNT) {
        return PCA9555_ERR_PARAM;
    }
    return write_led_mask((uint8_t)(s_led_mask ^ (1U << index)));
}

/** @brief 点亮全部 LED */
int board_led_all_on(void)
{
    return write_led_mask(0xFFU);
}

/** @brief 熄灭全部 LED */
int board_led_all_off(void)
{
    return write_led_mask(0x00U);
}

/** @brief 获取当前 LED 状态掩码 */
uint8_t board_led_get_mask(void)
{
    return s_led_mask;
}
