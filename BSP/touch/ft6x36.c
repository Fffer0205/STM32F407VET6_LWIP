/**
 * @file     ft6x36.c
 * @brief    FT6x36 电容触摸屏驱动实现（PD10/PE13 软件 I2C）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     寄存器：0x02 TD_STATUS（触摸点数低 4 位），0x03~0x06 P1_XH/XL/YH/YL
 *           P1_XH bit7:6 = 事件类型，X = ((XH & 0x0F) << 8) | XL，Y 同理
 *           上电默认轮询模式，I2C 读取即可获得当前触摸状态
 */

#include "ft6x36.h"
#include "soft_i2c.h"
#include "main.h"

/** @brief 寄存器：触摸点数（bit3:0 为有效点数，最大 2） */
#define FT6X36_REG_TD_STATUS    0x02U
/** @brief 寄存器：第一点坐标起始（XH, XL, YH, YL 连续 4 字节） */
#define FT6X36_REG_P1_XH        0x03U
/** @brief 寄存器：芯片 ID（调试用） */
#define FT6X36_REG_CHIP_ID      0xA3U

/** @brief 触摸点数掩码 @note TD_STATUS 只有低 4 位有效 */
#define FT6X36_TD_MASK          0x0FU

/** @brief 触摸总线引脚描述 */
static const soft_i2c_bus_t s_touch_bus = {
    FT6X36_SCL_PORT, FT6X36_SCL_PIN,
    FT6X36_SDA_PORT, FT6X36_SDA_PIN
};

/** @brief 初始化触摸 I2C 并探测触摸芯片 */
int ft6x36_init(void)
{
    uint8_t id = 0U;
    int ret;

    soft_i2c_bus_init(&s_touch_bus);

    /* 触摸芯片与 LCD 共用复位脚，复位后需要最长约 300ms 才能响应 I2C；
     * st7789_init 已等待 200ms 并完成刷屏，这里再补一小段余量 */
    HAL_Delay(50);

    ret = soft_i2c_bus_mem_read(&s_touch_bus, FT6X36_I2C_ADDR, FT6X36_REG_CHIP_ID, &id, 1U);
    if (ret != SOFT_I2C_OK) {
        return FT6X36_ERR_I2C;
    }
    return FT6X36_OK;
}

/** @brief 读取触摸芯片 ID */
int ft6x36_read_id(uint8_t *id)
{
    if (id == NULL) {
        return FT6X36_ERR_PARAM;
    }
    return soft_i2c_bus_mem_read(&s_touch_bus, FT6X36_I2C_ADDR, FT6X36_REG_CHIP_ID, id, 1U);
}

/** @brief 读取单点触摸信息 */
int ft6x36_read(ft6x36_touch_t *touch)
{
    uint8_t buf[5];
    uint8_t td;
    int ret;

    if (touch == NULL) {
        return FT6X36_ERR_PARAM;
    }

    /* 一次连续读 TD_STATUS + P1_XH/XL/YH/YL，减少 I2C 事务 */
    ret = soft_i2c_bus_mem_read(&s_touch_bus, FT6X36_I2C_ADDR, FT6X36_REG_TD_STATUS,
                                buf, sizeof(buf));
    if (ret != SOFT_I2C_OK) {
        return FT6X36_ERR_I2C;
    }

    td = buf[0] & FT6X36_TD_MASK;
    if ((td == 0U) || (td > 2U)) {
        return 0;
    }

    touch->event = (uint8_t)((buf[1] >> 6) & 0x03U);
    touch->x = (uint16_t)(((uint16_t)(buf[1] & 0x0FU) << 8) | buf[2]);
    touch->y = (uint16_t)(((uint16_t)(buf[3] & 0x0FU) << 8) | buf[4]);

    /* 抬起事件不视为触摸，避免松手瞬间被误判为一次新的触摸 */
    if (touch->event == FT6X36_EVT_LIFT_UP) {
        return 0;
    }
    return 1;
}
