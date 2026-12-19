/**
 * @file     st7789_port.h
 * @brief    ST7789 硬件端口层声明（SPI1 + GPIO + DMA2）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     引脚与天空星·筑基学习板 LCD 接口一致：
 *           SCLK=PA5(SPI1_SCK)  SDA=PB5(SPI1_MOSI)  DC=PD14  CS=PE14  RST=PE1  BL=PB8
 *           背光低电平点亮
 */

#ifndef __ST7789_PORT_H__
#define __ST7789_PORT_H__

#include <stdint.h>
#include <stddef.h>
#include "stm32f4xx_hal.h"

/*================ 硬件引脚配置 ================*/
#define ST7789_PIN_DC_PORT      GPIOD
#define ST7789_PIN_DC           GPIO_PIN_14
#define ST7789_PIN_RST_PORT     GPIOE
#define ST7789_PIN_RST          GPIO_PIN_1
#define ST7789_PIN_CS_PORT      GPIOE
#define ST7789_PIN_CS           GPIO_PIN_14
#define ST7789_PIN_BL_PORT      GPIOB
#define ST7789_PIN_BL           GPIO_PIN_8

/*================ 接口声明 ================*/
/**
 * @brief  初始化 LCD 控制引脚、SPI1 与 DMA2
 * @return 0 成功
 * @warning 会占用 PA5/PB5/PD14/PE1/PE14/PB8、SPI1、DMA2 Stream3 Channel3
 */
int st7789_port_init(void);

/** @brief 片选拉低（选中） */
void st7789_port_select(void);
/** @brief 片选拉高（取消选中） */
void st7789_port_unselect(void);

/** @brief DC 置高（数据） */
void st7789_port_dc_set(void);
/** @brief DC 置低（命令） */
void st7789_port_dc_clr(void);
/** @brief RST 置高 */
void st7789_port_reset_set(void);
/** @brief RST 置低 */
void st7789_port_reset_clr(void);
/** @brief 打开背光（PB8 低电平） */
void st7789_port_backlight_on(void);
/** @brief 关闭背光（PB8 高电平） */
void st7789_port_backlight_off(void);

/**
 * @brief  通过 SPI1 发送一段数据
 * @param  data  待发送数据
 * @param  len   字节数，0 直接返回
 * @note   调用方需先用 st7789_port_select() 选中、发送完再 st7789_port_unselect()；
 *         阻塞到发送完成（DMA 等待或轮询）
 */
void st7789_port_spi_tx(const uint8_t *data, size_t len);

/** @brief 毫秒延时 */
#define st7789_port_delay_ms(ms)   HAL_Delay(ms)

#endif /* __ST7789_PORT_H__ */
