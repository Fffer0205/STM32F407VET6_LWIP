/**
 * @file     Ws2812.h
 * @brief    板载 3 颗 WS2812B（LED13~LED15）驱动 + 灯效引擎
 * @author   fffer
 * @date     2026-12-19
 * @version  V2.0
 * @email    2719406056@qq.com
 * @note     数据链路：PA3(TIM5_CH4) -> U61/U62 -> ON_BOARD_RGB_DATA_OUT
 *           -> LED13 -> LED14 -> LED15，串行级联，颜色顺序 GRB
 *           U61 选择端 ONBOARD-RGB_OR_EXT-RGB_SWITCH 由 PCA9555 IO0_6 控制，低电平选板载灯珠
 *           发送缓冲 = [前导复位 0][每灯 24 bit][尾部复位 0]，PWM+DMA 一次性发送
 *           灯效引擎非阻塞：主循环周期调用 ws2812_run_effect(HAL_GetTick())
 */

#ifndef _WS2812_H_
#define _WS2812_H_

#include <stdint.h>

/** @brief 板载 WS2812 灯珠数量 @note 合法索引 0~2，依次对应 LED13、LED14、LED15 */
#define WS2812_MAX_LEDS         3U

/** @brief 灯珠索引 */
#define WS2812_LED13            0U
#define WS2812_LED14            1U
#define WS2812_LED15            2U

/** @brief PWM 时序参数 @note 单位：TIM5 计数（84MHz），1 bit 周期 = 105 计数 = 1.25us */
#define WS2812_T0H              25U
#define WS2812_T1H              50U
/** @brief 前导/尾部复位槽位数 @note 每槽 1.25us，500 槽约 625us，满足 >50us 复位要求 */
#define WS2812_RESET_LEN        500U

/** @brief 灯效类型 */
typedef enum {
    EFFECT_STATIC = 0,          /* 静态，仅发送一次后停止 */
    EFFECT_BLINK,               /* 全亮/全灭闪烁 */
    EFFECT_BREATH,              /* 三色灯珠依次呼吸 */
    EFFECT_COLOR_WIPE,          /* 逐颗随机颜色流水 */
    EFFECT_COLOR_WIPE_INVERSE,  /* 反向逐颗随机颜色流水 */
    EFFECT_COLOR_WIPE_REVERSE,  /* 逐颗随机颜色流水（反向索引） */
    EFFECT_RAINBOW,             /* 彩虹循环 */
    EFFECT_COUNT
} EffectType;

/**
 * @brief  初始化 PA3/TIM5_CH4/DMA1，清空灯珠并选通板载 RGB 通路
 * @return 0 成功；负值为 PCA9555 I2C 错误码（通路选择失败，定时器仍已初始化）
 * @warning 会占用 PA3、TIM5、DMA1 Stream3 Channel6；需先调用 board_led_init() 初始化 PCA9555
 */
int ws2812_init(void);

/**
 * @brief  设置单颗灯珠颜色到发送缓冲（不立即发送）
 * @param  index  灯珠索引，0 ~ WS2812_MAX_LEDS-1，越界忽略
 * @param  r      红色分量，0~255
 * @param  g      绿色分量，0~255
 * @param  b      蓝色分量，0~255
 * @warning 不可在 DMA 发送期间调用，调用前先 ws2812_wait_for_ready()
 */
void ws2812_set_pixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief  设置全部灯珠为同一颜色到发送缓冲（不立即发送）
 * @param  r  红色分量，0~255
 * @param  g  绿色分量，0~255
 * @param  b  蓝色分量，0~255
 * @warning 不可在 DMA 发送期间调用，调用前先 ws2812_wait_for_ready()
 */
void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief  启动一次 PWM+DMA 发送（非阻塞）
 * @note    发送内容包括前导复位、全部灯珠数据、尾部复位
 * @warning 上一次发送未完成时调用会先阻塞等待其完成
 */
void ws2812_update(void);

/**
 * @brief  等待当前 DMA 发送完成并停止 DMA
 * @warning 阻塞约 1.4ms（整帧含前导/尾部复位），不可在中断中调用
 */
void ws2812_wait_for_ready(void);

/**
 * @brief  切换灯效并复位灯效状态
 * @param  effect  灯效类型，见 EffectType
 */
void ws2812_set_effect(EffectType effect);

/**
 * @brief  设置灯效刷新间隔
 * @param  speed_ms  单位 ms，合法范围 1~10000，建议 10
 */
void ws2812_set_speed(uint32_t speed_ms);

/**
 * @brief  推动灯效状态机，主循环周期调用
 * @param  current_time  当前毫秒时基（HAL_GetTick()）
 * @note    内部按 speed_ms 限速；STATIC 灯效不重复发送
 */
void ws2812_run_effect(uint32_t current_time);

#endif /* _WS2812_H_ */
