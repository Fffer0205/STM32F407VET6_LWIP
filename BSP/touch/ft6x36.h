/**
 * @file     ft6x36.h
 * @brief    FT6x36 电容触摸屏驱动（I2C 地址 0x38，屏扩展板 2.0 寸屏）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     使用独立软件 I2C：SCL = PD10，SDA = PE13（开漏，扩展板已有 4.7k 上拉）
 *           RESET 与 LCD 复位脚 PE1 共用（由 st7789_init 复位时一并复位），本驱动不再单独控制
 *           轮询模式（上电默认），主循环周期性调用 ft6x36_read 查询是否触摸
 *           仅主机模式，阻塞式，不可在中断中调用
 */

#ifndef _FT6X36_H_
#define _FT6X36_H_

#include <stdint.h>
#include "stm32f4xx_hal.h"

/** @brief FT6x36 7 位 I2C 地址（不含读写位） */
#define FT6X36_I2C_ADDR         0x38U

/** @brief 触摸 I2C SCL 引脚 @note PD10，开漏输出 */
#define FT6X36_SCL_PORT         GPIOD
#define FT6X36_SCL_PIN          GPIO_PIN_10
/** @brief 触摸 I2C SDA 引脚 @note PE13，开漏输出 */
#define FT6X36_SDA_PORT         GPIOE
#define FT6X36_SDA_PIN          GPIO_PIN_13

/** @brief 返回值：成功 */
#define FT6X36_OK               0
/** @brief 返回值：I2C 通信失败（负值，具体参见 SOFT_I2C_ERR_*） */
#define FT6X36_ERR_I2C          -1
/** @brief 返回值：参数非法（空指针） */
#define FT6X36_ERR_PARAM        -2

/** @brief 触摸事件类型 @note 对应 P1_XH 高 2 位 */
#define FT6X36_EVT_PRESS_DOWN   0x00U   /* 按下 */
#define FT6X36_EVT_LIFT_UP      0x01U   /* 抬起 */
#define FT6X36_EVT_CONTACT      0x02U   /* 持续接触 */
#define FT6X36_EVT_NO_EVENT     0x03U   /* 无事件 */

/** @brief 单点触摸信息 */
typedef struct {
    uint16_t x;         /* 触摸 X 坐标，单位像素 */
    uint16_t y;         /* 触摸 Y 坐标，单位像素 */
    uint8_t  event;     /* 事件类型，见 FT6X36_EVT_* */
} ft6x36_touch_t;

/**
 * @brief  初始化触摸 I2C 引脚并探测触摸芯片
 * @return FT6X36_OK 成功；FT6X36_ERR_I2C 触摸芯片无应答
 * @warning 会占用 PD10/PE13 及 DWT->CYCCNT；调用前需确保 LCD 复位（PE1）已完成
 * @note    初始化后触摸芯片处于上电默认的轮询模式（G_MODE=0）
 */
int ft6x36_init(void);

/**
 * @brief  读取触摸屏当前状态（单点）
 * @param  touch  触摸信息输出，不可为 NULL；仅在返回 1 时有效
 * @return 1 有触摸（按下或持续接触）；0 无触摸或已抬起；负值为 FT6X36_ERR_* 错误码
 * @warning 阻塞式 I2C 读取，不可在中断中调用；不可与同总线的其它 I2C 操作并发
 */
int ft6x36_read(ft6x36_touch_t *touch);

/**
 * @brief  读取触摸芯片 ID（调试用）
 * @param  id  芯片 ID 输出，不可为 NULL
 * @return FT6X36_OK 成功；负值为 I2C 错误码
 * @note   FT6236/FT6336 等型号返回值不同（常见 0x06/0x64 等），仅用于确认 I2C 通路正常
 */
int ft6x36_read_id(uint8_t *id);

#endif /* _FT6X36_H_ */
