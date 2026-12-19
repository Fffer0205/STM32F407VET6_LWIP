/**
 * @file     aht20.c
 * @brief    AHT20-F 温湿度传感器驱动实现
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     命令：0xBE 0x08 0x00 初始化/校准，0xAC 0x33 0x00 触发测量，0x71 读状态
 *           原始数据 20 位：湿度 = raw / 2^20 * 100 %RH
 *                            温度 = raw / 2^20 * 200 - 50 ℃
 *           底层为软件 I2C（PB6/PB7），阻塞式
 */

#include "aht20.h"
#include "soft_i2c.h"
#include "main.h"

/** @brief 命令：初始化/校准 */
#define AHT20_CMD_INIT          0xBEU
/** @brief 命令：触发测量 */
#define AHT20_CMD_TRIGGER       0xACU
/** @brief 命令：读状态 */
#define AHT20_CMD_STATUS        0x71U

/** @brief 状态字节：忙标志 */
#define AHT20_STATUS_BUSY       0x80U
/** @brief 状态字节：已校准标志 */
#define AHT20_STATUS_CAL        0x08U

/** @brief 上电后等待时间（ms） */
#define AHT20_POWERON_MS        40U
/** @brief 初始化/校准等待时间（ms） */
#define AHT20_INIT_MS           10U
/** @brief 测量转换等待时间（ms），手册最大 80ms */
#define AHT20_MEASURE_MS        80U

/** @brief 读状态字节 */
int aht20_read_status(uint8_t *status)
{
    if (status == NULL) {
        return AHT20_ERR_PARAM;
    }
    return soft_i2c_mem_read(AHT20_I2C_ADDR, AHT20_CMD_STATUS, status, 1U);
}

/**
 * @brief  发送初始化命令并等待校准完成
 * @return AHT20_OK 成功；负值为 I2C 错误码或 AHT20_ERR_* 错误码
 */
static int aht20_calibrate(void)
{
    const uint8_t cmd[3] = {AHT20_CMD_INIT, 0x08U, 0x00U};
    uint8_t status = 0U;
    int ret;

    ret = soft_i2c_write(AHT20_I2C_ADDR, cmd, sizeof(cmd));
    if (ret != SOFT_I2C_OK) {
        return ret;
    }
    HAL_Delay(AHT20_INIT_MS);

    /* 读状态：0x71 + 读 1 字节 */
    ret = aht20_read_status(&status);
    if (ret != AHT20_OK) {
        return ret;
    }
    return ((status & AHT20_STATUS_CAL) != 0U) ? AHT20_OK : AHT20_ERR_NOT_CAL;
}

/** @brief 初始化 AHT20 */
int aht20_init(void)
{
    uint8_t status = 0U;
    int ret;

    soft_i2c_init();

    /* 上电稳定后再通信 */
    HAL_Delay(AHT20_POWERON_MS);

    /* 先读状态，确认器件在线并判断是否已校准 */
    ret = aht20_read_status(&status);
    if (ret != AHT20_OK) {
        return ret;
    }
    if (((status & AHT20_STATUS_CAL) != 0U) && ((status & AHT20_STATUS_BUSY) == 0U)) {
        return AHT20_OK;
    }

    /* 未校准则发送初始化命令 */
    return aht20_calibrate();
}

/** @brief 触发一次测量并读取温湿度 */
int aht20_read(aht20_data_t *data)
{
    const uint8_t cmd[3] = {AHT20_CMD_TRIGGER, 0x33U, 0x00U};
    uint8_t buf[6];
    uint32_t raw_h;
    uint32_t raw_t;
    float temperature;
    float humidity;
    int ret;

    if (data == NULL) {
        return AHT20_ERR_PARAM;
    }

    ret = soft_i2c_write(AHT20_I2C_ADDR, cmd, sizeof(cmd));
    if (ret != SOFT_I2C_OK) {
        return ret;
    }
    HAL_Delay(AHT20_MEASURE_MS);

    ret = soft_i2c_read(AHT20_I2C_ADDR, buf, sizeof(buf));
    if (ret != SOFT_I2C_OK) {
        return ret;
    }
    if ((buf[0] & AHT20_STATUS_BUSY) != 0U) {
        return AHT20_ERR_BUSY;
    }

    raw_h = ((uint32_t)buf[1] << 12) | ((uint32_t)buf[2] << 4) | ((uint32_t)buf[3] >> 4);
    raw_t = (((uint32_t)buf[3] & 0x0FU) << 16) | ((uint32_t)buf[4] << 8) | (uint32_t)buf[5];

    humidity    = ((float)raw_h / 1048576.0f) * 100.0f;
    temperature = ((float)raw_t / 1048576.0f) * 200.0f - 50.0f;

    if ((humidity < 0.0f || humidity > 100.0f) || (temperature < -40.0f || temperature > 85.0f)) {
        return AHT20_ERR_DATA;
    }

    data->temperature = temperature;
    data->humidity    = humidity;
    return AHT20_OK;
}
