/**
 * @file     pca9555.h
 * @brief    PCA9555PW 16 位 I2C GPIO 扩展器驱动
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     天空星筑基学习板：U44，7 位地址 0x20（A2/A1/A0 接地），
 *           IO1_0~IO1_7 驱动 8 颗板载 LED（低电平点亮）
 *           底层使用软件 I2C（PB6/PB7），所有接口均为阻塞式，不可在中断中调用
 */

#ifndef _PCA9555_H_
#define _PCA9555_H_

#include <stdint.h>

/** @brief 7 位 I2C 从机地址 @note 由 A2/A1/A0 引脚决定，本板 A2=A1=A0=0 时为 0x20 */
#define PCA9555_I2C_ADDR            0x20U

/** @brief 寄存器地址 */
#define PCA9555_REG_INPUT0          0x00U   /* 端口 0 输入 */
#define PCA9555_REG_INPUT1          0x01U   /* 端口 1 输入 */
#define PCA9555_REG_OUTPUT0         0x02U   /* 端口 0 输出锁存 */
#define PCA9555_REG_OUTPUT1         0x03U   /* 端口 1 输出锁存 */
#define PCA9555_REG_POLARITY0       0x04U   /* 端口 0 极性反转 */
#define PCA9555_REG_POLARITY1       0x05U   /* 端口 1 极性反转 */
#define PCA9555_REG_CONFIG0         0x06U   /* 端口 0 方向配置（1=输入, 0=输出） */
#define PCA9555_REG_CONFIG1         0x07U   /* 端口 1 方向配置（1=输入, 0=输出） */

/** @brief 端口号 */
#define PCA9555_PORT0               0U
#define PCA9555_PORT1               1U

/** @brief 返回值：成功 */
#define PCA9555_OK                  0
/** @brief 返回值：I2C 从机无应答 */
#define PCA9555_ERR_NACK           -1
/** @brief 返回值：I2C 等待 SCL 释放超时 */
#define PCA9555_ERR_TIMEOUT        -2
/** @brief 返回值：参数非法（端口号错、空指针、引脚号越界等） */
#define PCA9555_ERR_PARAM          -3

/**
 * @brief  初始化 PCA9555：初始化软件 I2C，端口 0/1 全部配置为输出，输出默认高电平
 * @return PCA9555_OK 成功；负值为 I2C 通信错误码
 * @warning 会初始化软件 I2C 并占用 PB6/PB7；调用前确认这两个引脚未被其它功能使用
 * @note   先把输出锁存写为全高（本板 LED 熄灭）再切为输出，避免切换瞬间引脚输出低电平误点亮
 */
int pca9555_init(void);

/**
 * @brief  写端口输出锁存
 * @param  port   PCA9555_PORT0 / PCA9555_PORT1
 * @param  value  8 位输出值，bit0 对应 IOx_0，bit7 对应 IOx_7
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_write_port(uint8_t port, uint8_t value);

/**
 * @brief  读端口输入电平
 * @param  port   PCA9555_PORT0 / PCA9555_PORT1
 * @param  value  输入电平输出，不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_read_port(uint8_t port, uint8_t *value);

/**
 * @brief  读端口输出锁存（可用于读-改-写）
 * @param  port   PCA9555_PORT0 / PCA9555_PORT1
 * @param  value  输出锁存值输出，不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_read_output(uint8_t port, uint8_t *value);

/**
 * @brief  配置端口方向
 * @param  port     PCA9555_PORT0 / PCA9555_PORT1
 * @param  config   方向配置，位=1 输入，位=0 输出
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_set_direction(uint8_t port, uint8_t config);

/**
 * @brief  读端口方向配置
 * @param  port     PCA9555_PORT0 / PCA9555_PORT1
 * @param  config   方向配置输出，不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_get_direction(uint8_t port, uint8_t *config);

/**
 * @brief  配置端口输入极性反转
 * @param  port      PCA9555_PORT0 / PCA9555_PORT1
 * @param  polarity  极性配置，位=1 反转，位=0 不反转
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_set_polarity(uint8_t port, uint8_t polarity);

/**
 * @brief  控制单个引脚输出电平
 * @param  port   PCA9555_PORT0 / PCA9555_PORT1
 * @param  pin    引脚号，取值 0~7，越界返回 PCA9555_ERR_PARAM
 * @param  level  引脚实际电平，0 低 / 非 0 高
 * @return PCA9555_OK 成功；负值为错误码
 * @note   内部为读-改-写（先读输出锁存再改单 bit 写回），不可重入
 */
int pca9555_write_pin(uint8_t port, uint8_t pin, uint8_t level);

/**
 * @brief  读单个引脚输入电平
 * @param  port   PCA9555_PORT0 / PCA9555_PORT1
 * @param  pin    引脚号，取值 0~7，越界返回 PCA9555_ERR_PARAM
 * @param  level  电平输出（0/1），不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_read_pin(uint8_t port, uint8_t pin, uint8_t *level);

/**
 * @brief  一次写入两个端口输出
 * @param  value  16 位输出值，低 8 位 = 端口 0，高 8 位 = 端口 1
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_write_word(uint16_t value);

/**
 * @brief  一次读出两个端口输出锁存
 * @param  value  输出值，低 8 位 = 端口 0，高 8 位 = 端口 1，不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_read_word(uint16_t *value);

/**
 * @brief  一次读出两个端口输入
 * @param  value  输入值，低 8 位 = 端口 0，高 8 位 = 端口 1，不可为 NULL
 * @return PCA9555_OK 成功；负值为错误码
 */
int pca9555_read_input_word(uint16_t *value);

#endif /* _PCA9555_H_ */
