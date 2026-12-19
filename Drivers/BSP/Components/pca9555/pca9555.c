/**
 * @file     pca9555.c
 * @brief    PCA9555PW 16 位 I2C GPIO 扩展器驱动实现
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     寄存器按类型成对排列（INPUT0/1、OUTPUT0/1、POLARITY0/1、CONFIG0/1），
 *           端口 0/1 的寄存器地址差 1，通过 port_to_reg_base 统一换算
 *           底层为软件 I2C（PB6/PB7），阻塞式
 */

#include "pca9555.h"
#include "soft_i2c.h"

/**
 * @brief  把端口号换算成寄存器地址偏移
 * @param  port  端口号
 * @param  base  偏移输出：端口 0 -> 0，端口 1 -> 1
 * @return PCA9555_OK 成功；PCA9555_ERR_PARAM 端口号非法
 */
static int port_to_reg_base(uint8_t port, uint8_t *base)
{
    if (port == PCA9555_PORT0) {
        *base = 0U;
        return PCA9555_OK;
    }
    if (port == PCA9555_PORT1) {
        *base = 1U;
        return PCA9555_OK;
    }
    return PCA9555_ERR_PARAM;
}

/**
 * @brief  写单个寄存器
 * @param  reg    寄存器地址
 * @param  value  写入值
 * @return 0 成功；负值为 I2C 错误码
 */
static int write_reg(uint8_t reg, uint8_t value)
{
    return soft_i2c_mem_write(PCA9555_I2C_ADDR, reg, &value, 1U);
}

/**
 * @brief  读单个寄存器
 * @param  reg    寄存器地址
 * @param  value  读出值输出
 * @return 0 成功；负值为 I2C 错误码
 */
static int read_reg(uint8_t reg, uint8_t *value)
{
    return soft_i2c_mem_read(PCA9555_I2C_ADDR, reg, value, 1U);
}

/** @brief 初始化 PCA9555：软件 I2C 初始化，端口 0/1 全输出，输出默认高电平 */
int pca9555_init(void)
{
    const uint8_t zero[2] = {0x00U, 0x00U};
    int ret;

    soft_i2c_init();

    /* 先写输出锁存为全 1（LED 熄灭），再把方向配置为全输出 */
    ret = pca9555_write_word(0xFFFFU);
    if (ret != PCA9555_OK) {
        return ret;
    }
    ret = soft_i2c_mem_write(PCA9555_I2C_ADDR, PCA9555_REG_CONFIG0, zero, 2U);
    if (ret != PCA9555_OK) {
        return ret;
    }
    /* 极性不反转 */
    return soft_i2c_mem_write(PCA9555_I2C_ADDR, PCA9555_REG_POLARITY0, zero, 2U);
}

/** @brief 写端口输出锁存 */
int pca9555_write_port(uint8_t port, uint8_t value)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if (ret != PCA9555_OK) {
        return ret;
    }
    return write_reg((uint8_t)(PCA9555_REG_OUTPUT0 + base), value);
}

/** @brief 读端口输入电平 */
int pca9555_read_port(uint8_t port, uint8_t *value)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if ((ret != PCA9555_OK) || (value == NULL)) {
        return PCA9555_ERR_PARAM;
    }
    return read_reg((uint8_t)(PCA9555_REG_INPUT0 + base), value);
}

/** @brief 读端口输出锁存 */
int pca9555_read_output(uint8_t port, uint8_t *value)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if ((ret != PCA9555_OK) || (value == NULL)) {
        return PCA9555_ERR_PARAM;
    }
    return read_reg((uint8_t)(PCA9555_REG_OUTPUT0 + base), value);
}

/** @brief 配置端口方向 */
int pca9555_set_direction(uint8_t port, uint8_t config)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if (ret != PCA9555_OK) {
        return ret;
    }
    return write_reg((uint8_t)(PCA9555_REG_CONFIG0 + base), config);
}

/** @brief 读端口方向配置 */
int pca9555_get_direction(uint8_t port, uint8_t *config)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if ((ret != PCA9555_OK) || (config == NULL)) {
        return PCA9555_ERR_PARAM;
    }
    return read_reg((uint8_t)(PCA9555_REG_CONFIG0 + base), config);
}

/** @brief 配置端口输入极性反转 */
int pca9555_set_polarity(uint8_t port, uint8_t polarity)
{
    uint8_t base;
    int ret = port_to_reg_base(port, &base);
    if (ret != PCA9555_OK) {
        return ret;
    }
    return write_reg((uint8_t)(PCA9555_REG_POLARITY0 + base), polarity);
}

/** @brief 控制单个引脚输出电平 */
int pca9555_write_pin(uint8_t port, uint8_t pin, uint8_t level)
{
    uint8_t value;
    int ret;

    if (pin > 7U) {
        return PCA9555_ERR_PARAM;
    }

    ret = pca9555_read_output(port, &value);
    if (ret != PCA9555_OK) {
        return ret;
    }

    if (level != 0U) {
        value |= (uint8_t)(1U << pin);
    } else {
        value &= (uint8_t)~(1U << pin);
    }
    return pca9555_write_port(port, value);
}

/** @brief 读单个引脚输入电平 */
int pca9555_read_pin(uint8_t port, uint8_t pin, uint8_t *level)
{
    uint8_t value;
    int ret;

    if ((pin > 7U) || (level == NULL)) {
        return PCA9555_ERR_PARAM;
    }

    ret = pca9555_read_port(port, &value);
    if (ret != PCA9555_OK) {
        return ret;
    }
    *level = (uint8_t)((value >> pin) & 0x01U);
    return PCA9555_OK;
}

/** @brief 一次写入两个端口输出 */
int pca9555_write_word(uint16_t value)
{
    uint8_t buf[2];

    buf[0] = (uint8_t)(value & 0xFFU);
    buf[1] = (uint8_t)((value >> 8) & 0xFFU);
    return soft_i2c_mem_write(PCA9555_I2C_ADDR, PCA9555_REG_OUTPUT0, buf, 2U);
}

/** @brief 一次读出两个端口输出锁存 */
int pca9555_read_word(uint16_t *value)
{
    uint8_t buf[2];
    int ret;

    if (value == NULL) {
        return PCA9555_ERR_PARAM;
    }
    ret = soft_i2c_mem_read(PCA9555_I2C_ADDR, PCA9555_REG_OUTPUT0, buf, 2U);
    if (ret == PCA9555_OK) {
        *value = (uint16_t)((uint16_t)buf[0] | ((uint16_t)buf[1] << 8));
    }
    return ret;
}

/** @brief 一次读出两个端口输入 */
int pca9555_read_input_word(uint16_t *value)
{
    uint8_t buf[2];
    int ret;

    if (value == NULL) {
        return PCA9555_ERR_PARAM;
    }
    ret = soft_i2c_mem_read(PCA9555_I2C_ADDR, PCA9555_REG_INPUT0, buf, 2U);
    if (ret == PCA9555_OK) {
        *value = (uint16_t)((uint16_t)buf[0] | ((uint16_t)buf[1] << 8));
    }
    return ret;
}
