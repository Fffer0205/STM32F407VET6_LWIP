/**
 * @file     soft_i2c.c
 * @brief    软件模拟 I2C 驱动实现（PB6 = SCL, PB7 = SDA）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     微秒延时基于 DWT->CYCCNT 忙等，soft_i2c_init 负责使能计数器
 *           每次释放 SCL 后都检查其是否真正变高，支持从机时钟延展
 */

#include "soft_i2c.h"
#include "main.h"

/** @brief 等待 SCL 被从机释放（时钟延展）的最大循环次数 @note 按 168MHz 主频估算约数毫秒，超时返回 SOFT_I2C_ERR_TIMEOUT */
#define SOFT_I2C_STRETCH_TIMEOUT   100000U

/**
 * @brief  基于 DWT 周期计数器的微秒级忙等延时
 * @param  us  延时时间，单位 us
 * @note   依赖 soft_i2c_init 已使能 DWT->CYCCNT；SystemCoreClock 变化后自动按新主频换算
 */
static void delay_us(uint32_t us)
{
    uint32_t ticks_per_us = SystemCoreClock / 1000000U;
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * ticks_per_us;

    while ((DWT->CYCCNT - start) < ticks) {
    }
}

/** @brief 拉低 SCL（开漏输出低） */
static void scl_low(void)
{
    HAL_GPIO_WritePin(SOFT_I2C_SCL_PORT, SOFT_I2C_SCL_PIN, GPIO_PIN_RESET);
}

/** @brief 释放 SCL（开漏输出高，由上拉拉高） */
static void scl_release(void)
{
    HAL_GPIO_WritePin(SOFT_I2C_SCL_PORT, SOFT_I2C_SCL_PIN, GPIO_PIN_SET);
}

/** @brief 拉低 SDA（开漏输出低） */
static void sda_low(void)
{
    HAL_GPIO_WritePin(SOFT_I2C_SDA_PORT, SOFT_I2C_SDA_PIN, GPIO_PIN_RESET);
}

/** @brief 释放 SDA（开漏输出高，由上拉拉高） */
static void sda_release(void)
{
    HAL_GPIO_WritePin(SOFT_I2C_SDA_PORT, SOFT_I2C_SDA_PIN, GPIO_PIN_SET);
}

/** @brief 读取 SDA 当前电平 @return 1 高电平；0 低电平 */
static uint8_t sda_read(void)
{
    return (HAL_GPIO_ReadPin(SOFT_I2C_SDA_PORT, SOFT_I2C_SDA_PIN) == GPIO_PIN_SET) ? 1U : 0U;
}

/**
 * @brief  释放 SCL 并等待其真正变高
 * @return SOFT_I2C_OK 变高；SOFT_I2C_ERR_TIMEOUT 等待超时
 * @note   从机时钟延展时会拉住 SCL，此处循环等待直到释放或超时
 */
static int scl_release_wait(void)
{
    uint32_t timeout = SOFT_I2C_STRETCH_TIMEOUT;

    scl_release();
    while (HAL_GPIO_ReadPin(SOFT_I2C_SCL_PORT, SOFT_I2C_SCL_PIN) == GPIO_PIN_RESET) {
        if (--timeout == 0U) {
            return SOFT_I2C_ERR_TIMEOUT;
        }
    }
    return SOFT_I2C_OK;
}

/** @brief 产生 I2C 起始条件：SCL 高期间 SDA 由高变低 */
static void i2c_start(void)
{
    sda_release();
    scl_release();
    delay_us(SOFT_I2C_DELAY_US);
    sda_low();
    delay_us(SOFT_I2C_DELAY_US);
    scl_low();
    delay_us(SOFT_I2C_DELAY_US);
}

/** @brief 产生 I2C 停止条件：SCL 高期间 SDA 由低变高 */
static void i2c_stop(void)
{
    sda_low();
    delay_us(SOFT_I2C_DELAY_US);
    scl_release();
    delay_us(SOFT_I2C_DELAY_US);
    sda_release();
    delay_us(SOFT_I2C_DELAY_US);
}

/**
 * @brief  发送一个字节并读取从机 ACK
 * @param  byte  待发送字节，高位先发
 * @return SOFT_I2C_OK 从机应答；SOFT_I2C_ERR_NACK 从机无应答；SOFT_I2C_ERR_TIMEOUT SCL 等待超时
 */
static int i2c_write_byte(uint8_t byte)
{
    uint8_t ack;

    for (uint8_t i = 0; i < 8U; i++) {
        if ((byte & 0x80U) != 0U) {
            sda_release();
        } else {
            sda_low();
        }
        byte <<= 1;
        delay_us(SOFT_I2C_DELAY_US);
        if (scl_release_wait() != SOFT_I2C_OK) {
            return SOFT_I2C_ERR_TIMEOUT;
        }
        delay_us(SOFT_I2C_DELAY_US);
        scl_low();
        delay_us(SOFT_I2C_DELAY_US);
    }

    /* 释放 SDA，在第 9 个时钟读取 ACK（低电平有效） */
    sda_release();
    delay_us(SOFT_I2C_DELAY_US);
    if (scl_release_wait() != SOFT_I2C_OK) {
        return SOFT_I2C_ERR_TIMEOUT;
    }
    delay_us(SOFT_I2C_DELAY_US);
    ack = sda_read();
    scl_low();
    delay_us(SOFT_I2C_DELAY_US);

    return (ack == 0U) ? SOFT_I2C_OK : SOFT_I2C_ERR_NACK;
}

/**
 * @brief  读取一个字节并向从机回 ACK 或 NACK
 * @param  byte      接收到的字节输出
 * @param  send_ack  非 0 回 ACK（后续还要继续读），0 回 NACK（最后一个字节）
 * @return SOFT_I2C_OK 成功；SOFT_I2C_ERR_TIMEOUT SCL 等待超时（此时 *byte 不更新）
 */
static int i2c_read_byte(uint8_t *byte, uint8_t send_ack)
{
    uint8_t value = 0U;

    sda_release();
    for (uint8_t i = 0; i < 8U; i++) {
        value <<= 1;
        delay_us(SOFT_I2C_DELAY_US);
        if (scl_release_wait() != SOFT_I2C_OK) {
            return SOFT_I2C_ERR_TIMEOUT;
        }
        delay_us(SOFT_I2C_DELAY_US);
        value |= sda_read();
        scl_low();
        delay_us(SOFT_I2C_DELAY_US);
    }

    /* 发送 ACK / NACK */
    if (send_ack != 0U) {
        sda_low();
    } else {
        sda_release();
    }
    delay_us(SOFT_I2C_DELAY_US);
    if (scl_release_wait() != SOFT_I2C_OK) {
        return SOFT_I2C_ERR_TIMEOUT;
    }
    delay_us(SOFT_I2C_DELAY_US);
    scl_low();
    sda_release();
    delay_us(SOFT_I2C_DELAY_US);

    *byte = value;
    return SOFT_I2C_OK;
}

/** @brief 初始化 PB6/PB7 为开漏输出并使能 DWT 周期计数器 */
void soft_i2c_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* 使能 DWT 周期计数器，用于微秒延时 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* 先释放总线为高电平 */
    HAL_GPIO_WritePin(SOFT_I2C_SCL_PORT, SOFT_I2C_SCL_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(SOFT_I2C_SDA_PORT, SOFT_I2C_SDA_PIN, GPIO_PIN_SET);

    GPIO_InitStruct.Pin = SOFT_I2C_SCL_PIN | SOFT_I2C_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_NOPULL;     /* 板上已有上拉电阻 */
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    delay_us(SOFT_I2C_DELAY_US * 2U);

    /* 总线恢复：若从机异常拉低 SDA，补 9 个 SCL 脉冲后再发 STOP */
    if (sda_read() == 0U) {
        for (uint8_t i = 0; i < 9U; i++) {
            scl_low();
            delay_us(SOFT_I2C_DELAY_US);
            scl_release();
            delay_us(SOFT_I2C_DELAY_US);
        }
        i2c_stop();
    }
}

/** @brief I2C 写操作 */
int soft_i2c_write(uint8_t addr7, const uint8_t *data, uint16_t len)
{
    int ret;

    if ((data == NULL) && (len != 0U)) {
        return SOFT_I2C_ERR_PARAM;
    }

    i2c_start();
    ret = i2c_write_byte((uint8_t)((addr7 << 1) | 0x00U));
    if (ret != SOFT_I2C_OK) {
        i2c_stop();
        return ret;
    }

    for (uint16_t i = 0; i < len; i++) {
        ret = i2c_write_byte(data[i]);
        if (ret != SOFT_I2C_OK) {
            i2c_stop();
            return ret;
        }
    }

    i2c_stop();
    return SOFT_I2C_OK;
}

/** @brief I2C 读操作 */
int soft_i2c_read(uint8_t addr7, uint8_t *data, uint16_t len)
{
    int ret;

    if ((data == NULL) || (len == 0U)) {
        return SOFT_I2C_ERR_PARAM;
    }

    i2c_start();
    ret = i2c_write_byte((uint8_t)((addr7 << 1) | 0x01U));
    if (ret != SOFT_I2C_OK) {
        i2c_stop();
        return ret;
    }

    for (uint16_t i = 0; i < len; i++) {
        ret = i2c_read_byte(&data[i], (i + 1U < len) ? 1U : 0U);
        if (ret != SOFT_I2C_OK) {
            i2c_stop();
            return ret;
        }
    }

    i2c_stop();
    return SOFT_I2C_OK;
}

/** @brief 写寄存器 */
int soft_i2c_mem_write(uint8_t addr7, uint8_t reg,
                       const uint8_t *data, uint16_t len)
{
    int ret;

    if ((data == NULL) && (len != 0U)) {
        return SOFT_I2C_ERR_PARAM;
    }

    i2c_start();
    ret = i2c_write_byte((uint8_t)((addr7 << 1) | 0x00U));
    if (ret == SOFT_I2C_OK) {
        ret = i2c_write_byte(reg);
    }
    for (uint16_t i = 0; (ret == SOFT_I2C_OK) && (i < len); i++) {
        ret = i2c_write_byte(data[i]);
    }
    i2c_stop();

    return ret;
}

/** @brief 读寄存器 */
int soft_i2c_mem_read(uint8_t addr7, uint8_t reg,
                      uint8_t *data, uint16_t len)
{
    int ret;

    if ((data == NULL) || (len == 0U)) {
        return SOFT_I2C_ERR_PARAM;
    }

    i2c_start();
    ret = i2c_write_byte((uint8_t)((addr7 << 1) | 0x00U));
    if (ret == SOFT_I2C_OK) {
        ret = i2c_write_byte(reg);
    }
    if (ret == SOFT_I2C_OK) {
        /* 重复起始 + 读方向 */
        sda_release();
        delay_us(SOFT_I2C_DELAY_US);
        if (scl_release_wait() != SOFT_I2C_OK) {
            ret = SOFT_I2C_ERR_TIMEOUT;
        } else {
            delay_us(SOFT_I2C_DELAY_US);
            sda_low();
            delay_us(SOFT_I2C_DELAY_US);
            scl_low();
            delay_us(SOFT_I2C_DELAY_US);
            sda_release();
            delay_us(SOFT_I2C_DELAY_US);
            ret = i2c_write_byte((uint8_t)((addr7 << 1) | 0x01U));
        }
    }
    for (uint16_t i = 0; (ret == SOFT_I2C_OK) && (i < len); i++) {
        ret = i2c_read_byte(&data[i], (i + 1U < len) ? 1U : 0U);
    }
    i2c_stop();

    return ret;
}
