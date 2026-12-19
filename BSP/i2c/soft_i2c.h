/**
 * @file     soft_i2c.h
 * @brief    软件模拟 I2C 驱动（默认总线 PB6 = SCL, PB7 = SDA，支持多总线实例）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.1
 * @email    2719406056@qq.com
 * @note     引脚配置为开漏输出，依赖板上外部上拉电阻
 *           默认总线适用于天空星筑基学习板 I2C1（经 PCA9517 缓冲器连接板载器件）
 *           触摸屏等第二路 I2C 可用 soft_i2c_bus_t 自定义引脚（如 PD10/PE13）
 *           仅实现主机模式；所有接口均为阻塞式忙等，非可重入，不可在中断中调用
 */

#ifndef _SOFT_I2C_H_
#define _SOFT_I2C_H_

#include <stdint.h>
#include <stddef.h>
#include "stm32f4xx_hal.h"

/** @brief I2C 半周期延时 @note 单位 us，SOFT_I2C_DELAY_US 约对应 100kHz 时钟；改小前先确认从机支持 */
#define SOFT_I2C_DELAY_US       5U

/** @brief 默认总线 SCL 引脚定义 @note PB6，开漏输出 */
#define SOFT_I2C_SCL_PORT       GPIOB
#define SOFT_I2C_SCL_PIN        GPIO_PIN_6
/** @brief 默认总线 SDA 引脚定义 @note PB7，开漏输出 */
#define SOFT_I2C_SDA_PORT       GPIOB
#define SOFT_I2C_SDA_PIN        GPIO_PIN_7

/** @brief 返回值：成功 */
#define SOFT_I2C_OK             0
/** @brief 返回值：从机未应答（NACK） */
#define SOFT_I2C_ERR_NACK      -1
/** @brief 返回值：等待 SCL 释放超时（从机长时间拉低 SCL） */
#define SOFT_I2C_ERR_TIMEOUT   -2
/** @brief 返回值：参数非法（空指针、长度非法等） */
#define SOFT_I2C_ERR_PARAM     -3

/** @brief 一条软件 I2C 总线的引脚描述 @note 两个引脚均配为开漏输出，需外部上拉 */
typedef struct {
    GPIO_TypeDef *scl_port;     /* SCL 所在端口 */
    uint16_t      scl_pin;      /* SCL 引脚号（GPIO_PIN_x） */
    GPIO_TypeDef *sda_port;     /* SDA 所在端口 */
    uint16_t      sda_pin;      /* SDA 引脚号（GPIO_PIN_x） */
} soft_i2c_bus_t;

/**
 * @brief  初始化默认总线 PB6/PB7 为开漏输出，并使能 DWT 周期计数器用于微秒延时
 * @warning 会改写 DWT->CYCCNT 并依赖 SystemCoreClock 为当前主频；若调试器占用 CYCCNT 可能影响延时
 * @note   初始化时若检测到 SDA 被从机拉低，会补 9 个 SCL 脉冲并发送 STOP 以恢复总线
 */
void soft_i2c_init(void);

/**
 * @brief  初始化一条自定义总线：配置引脚为开漏输出并使能 DWT 计数器
 * @param  bus  总线引脚描述，调用期间须保持有效（通常为静态变量）
 * @warning 会改写 DWT->CYCCNT；同一时间只读/写一条总线，接口不可重入
 * @note   初始化时若检测到 SDA 被从机拉低，会补 9 个 SCL 脉冲并发送 STOP 以恢复总线
 */
void soft_i2c_bus_init(const soft_i2c_bus_t *bus);

/**
 * @brief  写操作：START + addr(W) + data... + STOP
 * @param  addr7  7 位从机地址（不含读写位），合法范围 0x08~0x77
 * @param  data   数据缓冲区，len 非 0 时不可为 NULL
 * @param  len    数据长度，单位字节；为 0 时只发送地址
 * @return SOFT_I2C_OK 成功；负值为 SOFT_I2C_ERR_* 错误码
 * @warning 阻塞式忙等；不可重入，不可在中断中调用
 */
int soft_i2c_write(uint8_t addr7, const uint8_t *data, uint16_t len);

/**
 * @brief  读操作：START + addr(R) + data... + STOP
 * @param  addr7  7 位从机地址（不含读写位），合法范围 0x08~0x77
 * @param  data   接收缓冲区，不可为 NULL
 * @param  len    读取长度，单位字节；为 0 时返回 SOFT_I2C_ERR_PARAM
 * @return SOFT_I2C_OK 成功；负值为 SOFT_I2C_ERR_* 错误码
 * @note   最后一个字节主机回 NACK，其余字节回 ACK
 * @warning 阻塞式忙等；不可重入，不可在中断中调用
 */
int soft_i2c_read(uint8_t addr7, uint8_t *data, uint16_t len);

/**
 * @brief  写寄存器：START + addr(W) + reg + data... + STOP
 * @param  addr7  7 位从机地址（不含读写位），合法范围 0x08~0x77
 * @param  reg    寄存器地址（从机内部自动递增）
 * @param  data   数据缓冲区，len 非 0 时不可为 NULL
 * @param  len    数据长度，单位字节；为 0 时只发送寄存器地址
 * @return SOFT_I2C_OK 成功；负值为 SOFT_I2C_ERR_* 错误码
 * @warning 阻塞式忙等；不可重入，不可在中断中调用
 */
int soft_i2c_mem_write(uint8_t addr7, uint8_t reg,
                       const uint8_t *data, uint16_t len);

/**
 * @brief  读寄存器：START + addr(W) + reg + RESTART + addr(R) + data... + STOP
 * @param  addr7  7 位从机地址（不含读写位），合法范围 0x08~0x77
 * @param  reg    寄存器地址（从机内部自动递增）
 * @param  data   接收缓冲区，不可为 NULL
 * @param  len    读取长度，单位字节；为 0 时返回 SOFT_I2C_ERR_PARAM
 * @return SOFT_I2C_OK 成功；负值为 SOFT_I2C_ERR_* 错误码
 * @warning 阻塞式忙等；不可重入，不可在中断中调用
 */
int soft_i2c_mem_read(uint8_t addr7, uint8_t reg,
                      uint8_t *data, uint16_t len);

/*================ 自定义总线版本（与默认总线接口语义一致） ================*/
int soft_i2c_bus_write(const soft_i2c_bus_t *bus, uint8_t addr7,
                       const uint8_t *data, uint16_t len);
int soft_i2c_bus_read(const soft_i2c_bus_t *bus, uint8_t addr7,
                      uint8_t *data, uint16_t len);
int soft_i2c_bus_mem_write(const soft_i2c_bus_t *bus, uint8_t addr7, uint8_t reg,
                           const uint8_t *data, uint16_t len);
int soft_i2c_bus_mem_read(const soft_i2c_bus_t *bus, uint8_t addr7, uint8_t reg,
                          uint8_t *data, uint16_t len);

#endif /* _SOFT_I2C_H_ */
