/**
 * @file     Ws2812.c
 * @brief    板载 3 颗 WS2812B（LED13~LED15）驱动 + 灯效引擎实现
 * @author   fffer
 * @date     2026-12-19
 * @version  V2.0
 * @email    2719406056@qq.com
 * @note     灯效与缓冲结构参考 LCKFB Factory 示例移植为裸机版本（无 RT-Thread 信号量）
 *           TIM5 时钟 84MHz，ARR=104 => 1 bit = 105 计数 = 1.25us
 *           DMA1 Stream3 Channel6（TIM5_CH4 请求线），CC4 比较事件触发写 CCR4
 *           缓冲区含前导/尾部复位 0，DMA 发送结束后自然保持低电平，无需额外延时
 */

#include "Ws2812.h"
#include "pca9555.h"
#include "stm32f4xx_hal.h"

/** @brief RGB 通路选择引脚：PCA9555 IO0_6，低电平选板载 WS2812，高电平选外部接口 */
#define WS2812_SWITCH_PORT      PCA9555_PORT0
#define WS2812_SWITCH_PIN       6U
#define WS2812_SWITCH_ONBOARD   0U

/** @brief PWM 周期计数 @note 84MHz 下 105 计数 = 1.25us */
#define WS2812_PERIOD           104U

/** @brief 单颗灯珠数据位数 @note WS2812 每颗 24 bit（G8 + R8 + B8） */
#define WS2812_BITS_PER_LED     24U

/** @brief 发送缓冲总长度：前导复位 + 数据 + 尾部复位 */
#define WS2812_BUF_LEN          (WS2812_RESET_LEN + WS2812_MAX_LEDS * WS2812_BITS_PER_LED + WS2812_RESET_LEN)

/** @brief 发送缓冲，每 bit 一个 CCR4 比较值，0 表示低电平复位 */
static uint32_t s_buffer[WS2812_BUF_LEN];

/** @brief DMA 发送进行中标志 */
static volatile uint8_t s_busy = 0U;

/** @brief 灯效状态 */
static EffectType s_effect = EFFECT_STATIC;
static uint32_t s_speed_ms = 100U;
static uint32_t s_last_update = 0U;
static uint32_t s_effect_position = 0U;

/** @brief 简单伪随机数生成器，避免依赖 stdlib rand 的种子与重入问题 */
static uint32_t s_rand_state = 0x12345678U;
static uint32_t next_rand(void)
{
    s_rand_state = s_rand_state * 1103515245U + 12345U;
    return (s_rand_state >> 16) & 0x7FFFU;
}

/** @brief 停止 DMA 并清空状态 @note 复位缓冲尾部为 0，停在此处输出保持低电平 */
static void dma_stop(void)
{
    DMA1_Stream3->CR &= ~DMA_SxCR_EN;
    while ((DMA1_Stream3->CR & DMA_SxCR_EN) != 0U) {
    }
    DMA1->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
    TIM5->CCR4 = 0U;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->SR = 0U;
    s_busy = 0U;
}

/** @brief 初始化 PA3/TIM5_CH4/DMA1 并清空灯珠 */
int ws2812_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* 先把 RGB 通路切到板载灯珠；PCA9555 未初始化时会返回错误但不影响定时器初始化 */
    int ret = pca9555_write_pin(WS2812_SWITCH_PORT, WS2812_SWITCH_PIN, WS2812_SWITCH_ONBOARD);

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_TIM5_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    /* PA3 -> TIM5_CH4 */
    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM5;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* TIM5: 边沿对齐、向上计数、CCR4 预装载、PWM 模式 1 */
    TIM5->CR1 = 0U;
    TIM5->CR2 = 0U;
    TIM5->PSC = 0U;
    TIM5->ARR = WS2812_PERIOD;
    TIM5->CCR4 = 0U;
    TIM5->CCMR2 = TIM_CCMR2_OC4M_2 | TIM_CCMR2_OC4M_1 | TIM_CCMR2_OC4PE;
    TIM5->CCER = 0U;
    TIM5->CCER |= TIM_CCER_CC4E;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->SR = 0U;
    TIM5->DIER = TIM_DIER_CC4DE;   /* CC4 比较事件产生 DMA 请求（DMA1 请求线 TIM5_CH4） */
    TIM5->CR1 |= TIM_CR1_ARPE | TIM_CR1_CEN;

    /* DMA1 Stream3 Channel6: 内存 -> TIM5->CCR4，32 位，单次 */
    DMA1_Stream3->CR = 0U;
    while ((DMA1_Stream3->CR & DMA_SxCR_EN) != 0U) {
    }
    DMA1->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
    DMA1_Stream3->PAR = (uint32_t)&TIM5->CCR4;
    DMA1_Stream3->M0AR = (uint32_t)s_buffer;
    DMA1_Stream3->NDTR = 0U;
    DMA1_Stream3->CR = ((uint32_t)6U << DMA_SxCR_CHSEL_Pos)
                     | DMA_SxCR_MINC | DMA_SxCR_DIR_0
                     | DMA_SxCR_PSIZE_1 | DMA_SxCR_MSIZE_1
                     | DMA_SxCR_PL_1;

    /* 前导/尾部复位槽位清零 */
    for (uint32_t i = 0U; i < WS2812_RESET_LEN; i++) {
        s_buffer[i] = 0U;
    }
    for (uint32_t i = WS2812_RESET_LEN + WS2812_MAX_LEDS * WS2812_BITS_PER_LED; i < WS2812_BUF_LEN; i++) {
        s_buffer[i] = 0U;
    }
    ws2812_set_all(0U, 0U, 0U);
    s_effect = EFFECT_STATIC;
    s_speed_ms = 100U;
    s_last_update = 0U;
    s_effect_position = 0U;

    ws2812_update();
    return ret;
}

/** @brief 设置单颗灯珠颜色到发送缓冲（不立即发送） */
void ws2812_set_pixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index >= WS2812_MAX_LEDS) {
        return;
    }

    uint32_t *buf = &s_buffer[WS2812_RESET_LEN + index * WS2812_BITS_PER_LED];
    uint32_t color = ((uint32_t)g << 16) | ((uint32_t)r << 8) | (uint32_t)b;   /* GRB */

    for (int8_t i = 23; i >= 0; i--) {
        *buf++ = ((color & (1UL << i)) != 0U) ? WS2812_T1H : WS2812_T0H;
    }
}

/** @brief 设置全部灯珠为同一颜色到发送缓冲（不立即发送） */
void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b)
{
    for (uint16_t i = 0U; i < WS2812_MAX_LEDS; i++) {
        ws2812_set_pixel(i, r, g, b);
    }
}

/** @brief 等待当前 DMA 发送完成并停止 DMA */
void ws2812_wait_for_ready(void)
{
    if (s_busy == 0U) {
        return;
    }

    uint32_t timeout = 100000U;
    while ((DMA1->LISR & DMA_LISR_TCIF3) == 0U) {
        if (--timeout == 0U) {
            break;
        }
    }
    dma_stop();
}

/** @brief 启动一次 PWM+DMA 发送（非阻塞） */
void ws2812_update(void)
{
    ws2812_wait_for_ready();

    DMA1->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
    DMA1_Stream3->M0AR = (uint32_t)s_buffer;
    DMA1_Stream3->NDTR = WS2812_BUF_LEN;
    DMA1->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
    TIM5->SR &= ~TIM_SR_UIF;
    DMA1_Stream3->CR |= DMA_SxCR_EN;
    s_busy = 1U;
}

/** @brief 切换灯效并复位灯效状态 */
void ws2812_set_effect(EffectType effect)
{
    s_effect = effect;
    s_effect_position = 0U;
}

/** @brief 设置灯效刷新间隔 */
void ws2812_set_speed(uint32_t speed_ms)
{
    if (speed_ms == 0U) {
        speed_ms = 1U;
    }
    s_speed_ms = speed_ms;
}

/** @brief HSV 转 RGB，s 固定 1.0 */
static void hsv_to_rgb(float h, float s, float v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (s <= 0.0f) {
        uint8_t val = (uint8_t)(v * 255.0f);
        *r = val;
        *g = val;
        *b = val;
        return;
    }
    if (v <= 0.0f) {
        *r = 0U;
        *g = 0U;
        *b = 0U;
        return;
    }

    h = h - 360.0f * (float)(int)(h / 360.0f);
    if (h < 0.0f) {
        h += 360.0f;
    }

    int region = (int)(h / 60.0f);
    float fraction = (h - ((float)region * 60.0f)) / 60.0f;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * fraction);
    float t = v * (1.0f - s * (1.0f - fraction));

    switch (region) {
    case 0: *r = (uint8_t)(v * 255.0f); *g = (uint8_t)(t * 255.0f); *b = (uint8_t)(p * 255.0f); break;
    case 1: *r = (uint8_t)(q * 255.0f); *g = (uint8_t)(v * 255.0f); *b = (uint8_t)(p * 255.0f); break;
    case 2: *r = (uint8_t)(p * 255.0f); *g = (uint8_t)(v * 255.0f); *b = (uint8_t)(t * 255.0f); break;
    case 3: *r = (uint8_t)(p * 255.0f); *g = (uint8_t)(q * 255.0f); *b = (uint8_t)(v * 255.0f); break;
    case 4: *r = (uint8_t)(t * 255.0f); *g = (uint8_t)(p * 255.0f); *b = (uint8_t)(v * 255.0f); break;
    default: *r = (uint8_t)(v * 255.0f); *g = (uint8_t)(p * 255.0f); *b = (uint8_t)(q * 255.0f); break;
    }
}

/** @brief 推动灯效状态机 */
void ws2812_run_effect(uint32_t current_time)
{
    if ((uint32_t)(current_time - s_last_update) < s_speed_ms) {
        return;
    }

    /* 等待上一帧发送完毕再改缓冲 */
    ws2812_wait_for_ready();
    s_last_update = current_time;

    static uint8_t breath_val = 0U;
    static uint8_t breath_dir = 1U;
    static uint8_t breath_color_index = 0U;
    static uint32_t wipe_color = 0U;
    static uint16_t rainbow_offset = 0U;

    switch (s_effect) {
    case EFFECT_STATIC:
        return;

    case EFFECT_BLINK:
        if ((s_effect_position % 2U) == 0U) {
            ws2812_set_all(255U, 255U, 255U);
        } else {
            ws2812_set_all(0U, 0U, 0U);
        }
        s_effect_position++;
        break;

    case EFFECT_BREATH:
        if (breath_dir != 0U) {
            breath_val = (uint8_t)(breath_val + 5U);
            if (breath_val >= 250U) {
                breath_dir = 0U;
            }
        } else {
            breath_val = (uint8_t)(breath_val - 5U);
            if (breath_val <= 5U) {
                breath_dir = 1U;
                breath_color_index = (uint8_t)((breath_color_index + 1U) % 3U);
            }
        }
        switch (breath_color_index) {
        case 0: ws2812_set_pixel(0U, breath_val, 0U, 0U); break;
        case 1: ws2812_set_pixel(1U, 0U, breath_val, 0U); break;
        default: ws2812_set_pixel(2U, 0U, 0U, breath_val); break;
        }
        break;

    case EFFECT_COLOR_WIPE:
    case EFFECT_COLOR_WIPE_INVERSE:
    case EFFECT_COLOR_WIPE_REVERSE: {
        uint16_t idx;
        if (s_effect_position >= WS2812_MAX_LEDS) {
            s_effect_position = 0U;
            uint32_t rr = next_rand() % 80U;
            uint32_t gg = next_rand() % 80U;
            uint32_t bb = next_rand() % 80U;
            wipe_color = (rr << 16) | (gg << 8) | bb;
        }
        if (s_effect == EFFECT_COLOR_WIPE_INVERSE) {
            idx = (uint16_t)(WS2812_MAX_LEDS - 1U - s_effect_position);
        } else if (s_effect == EFFECT_COLOR_WIPE_REVERSE) {
            idx = (uint16_t)((WS2812_MAX_LEDS - 1U - s_effect_position) % WS2812_MAX_LEDS);
        } else {
            idx = (uint16_t)s_effect_position;
        }
        ws2812_set_pixel(idx,
                         (uint8_t)((wipe_color >> 16) & 0xFFU),
                         (uint8_t)((wipe_color >> 8) & 0xFFU),
                         (uint8_t)(wipe_color & 0xFFU));
        s_effect_position++;
        break;
    }

    case EFFECT_RAINBOW:
        rainbow_offset = (uint16_t)((rainbow_offset + 1U) % (360U * 2U));
        for (uint16_t i = 0U; i < WS2812_MAX_LEDS; i++) {
            float hue = ((float)i * 360.0f / (float)WS2812_MAX_LEDS) + (float)rainbow_offset;
            uint8_t r, g, b;
            hsv_to_rgb(hue, 1.0f, 0.9f, &r, &g, &b);
            ws2812_set_pixel(i, r, g, b);
        }
        break;

    default:
        return;
    }

    ws2812_update();
}
