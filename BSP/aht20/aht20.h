/**
 * @file     aht20.h
 * @brief    AHT20-F 温湿度传感器驱动（I2C 地址 0x38）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     复用软件 I2C（PB6 = SCL, PB7 = SDA），与 PCA9555 同一总线
 *           仅主机模式，阻塞式，不可在中断中调用
 *           测量一次约 80ms（HAL_Delay 忙等），主循环调用时注意节奏
 */

#ifndef _AHT20_H_
#define _AHT20_H_

#include <stdint.h>

/** @brief AHT20 7 位 I2C 地址（不含读写位） */
#define AHT20_I2C_ADDR          0x38U

/** @brief 返回值：成功 */
#define AHT20_OK                0
/** @brief 返回值：参数非法（空指针） */
#define AHT20_ERR_PARAM         -100
/** @brief 返回值：传感器忙（状态位 bit7 置位，测量未完成） */
#define AHT20_ERR_BUSY          -101
/** @brief 返回值：传感器未校准（状态位 bit3 为 0，初始化未完成） */
#define AHT20_ERR_NOT_CAL       -102
/** @brief 返回值：测量数据校验失败（数据量程越界） */
#define AHT20_ERR_DATA          -103

/** @brief 温湿度测量结果 */
typedef struct {
    float temperature;      /* 温度，单位 ℃ */
    float humidity;         /* 相对湿度，单位 %RH */
} aht20_data_t;

/**
 * @brief  初始化 AHT20：初始化软件 I2C 并检查/执行校准
 * @return AHT20_OK 成功；负值为 I2C 错误码或 AHT20_ERR_* 错误码
 * @warning 会调用 soft_i2c_init() 占用 PB6/PB7，与 PCA9555、AHT20 共用总线
 */
int aht20_init(void);

/**
 * @brief  触发一次测量并读取温湿度
 * @param  data  测量结果输出，不可为 NULL
 * @return AHT20_OK 成功；负值为 I2C 错误码或 AHT20_ERR_* 错误码
 * @note   内部阻塞约 80ms 等待转换完成；失败时 *data 不更新
 */
int aht20_read(aht20_data_t *data);

/**
 * @brief  读取状态字节
 * @param  status  状态输出，不可为 NULL
 * @return AHT20_OK 成功；负值为 I2C 错误码
 * @note   bit7=忙，bit3=已校准
 */
int aht20_read_status(uint8_t *status);

#endif /* _AHT20_H_ */
