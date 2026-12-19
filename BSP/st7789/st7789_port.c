/**
 * @file     st7789_port.c
 * @brief    ST7789 硬件端口层实现（SPI1 + GPIO + DMA2）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     SPI1 挂在 APB2(84MHz)，BR=0 分频 2 -> 42MHz，模式 0，MSB 先发，8 位
 *           TX 使用 DMA2 Stream3 Channel3，阻塞等待传输完成
 *           移植自 LCKFB Factory 示例的 RT-Thread 端口层，改为裸机寄存器实现
 */

#include "st7789_port.h"
#include "stm32f4xx_hal.h"

/** @brief 等待 SPI 空闲的超时计数 @note 防止 DMA/SPI 异常时死等 */
#define ST7789_SPI_TIMEOUT      100000U

/** @brief 配置 SPI1 为模式 0、8 位、MSB 先发、42MHz、软件 NSS */
static void spi1_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_SPI1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();

    /* PA5 -> SPI1_SCK, PB5 -> SPI1_MOSI */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    SPI1->CR1 = 0U;
    SPI1->CR2 = 0U;
    /* CPOL=1 CPHA=1(模式3，与 LCKFB 裸机 LCD 工程实测配置一致) MSTR=1 SSM=1 SSI=1 BR=000(/2) SPE=1 */
    SPI1->CR1 = SPI_CR1_CPOL | SPI_CR1_CPHA | SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_SPE;

    /* DMA2 Stream3 Channel3: 内存 -> SPI1->DR，字节，单次 */
    DMA2_Stream3->CR = 0U;
    while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0U) {
    }
    DMA2->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
    DMA2_Stream3->PAR = (uint32_t)&SPI1->DR;
    DMA2_Stream3->M0AR = 0U;
    DMA2_Stream3->NDTR = 0U;
    /* 注意：PSIZE/MSIZE 为 00 才是 8 位，置 *_0(01) 实际是 16 位，会与 8 位 SPI 错位 */
    DMA2_Stream3->CR = ((uint32_t)3U << DMA_SxCR_CHSEL_Pos)
                     | DMA_SxCR_MINC | DMA_SxCR_DIR_0
                     | DMA_SxCR_PL_1;
    SPI1->CR2 |= SPI_CR2_TXDMAEN;
}

/** @brief 初始化 LCD 控制引脚、SPI1 与 DMA2 */
int st7789_port_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* 控制引脚初始状态：DC 高、RST 高、CS 高、背光关（高） */
    HAL_GPIO_WritePin(ST7789_PIN_DC_PORT, ST7789_PIN_DC, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ST7789_PIN_RST_PORT, ST7789_PIN_RST, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ST7789_PIN_CS_PORT, ST7789_PIN_CS, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ST7789_PIN_BL_PORT, ST7789_PIN_BL, GPIO_PIN_SET);

    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;

    GPIO_InitStruct.Pin = ST7789_PIN_DC;
    HAL_GPIO_Init(ST7789_PIN_DC_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ST7789_PIN_RST;
    HAL_GPIO_Init(ST7789_PIN_RST_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ST7789_PIN_CS;
    HAL_GPIO_Init(ST7789_PIN_CS_PORT, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ST7789_PIN_BL;
    HAL_GPIO_Init(ST7789_PIN_BL_PORT, &GPIO_InitStruct);

    spi1_init();
    return 0;
}

/** @brief 片选拉低（选中） */
void st7789_port_select(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_CS_PORT, ST7789_PIN_CS, GPIO_PIN_RESET);
}

/** @brief 片选拉高（取消选中） */
void st7789_port_unselect(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_CS_PORT, ST7789_PIN_CS, GPIO_PIN_SET);
}

/** @brief DC 置高（数据） */
void st7789_port_dc_set(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_DC_PORT, ST7789_PIN_DC, GPIO_PIN_SET);
}

/** @brief DC 置低（命令） */
void st7789_port_dc_clr(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_DC_PORT, ST7789_PIN_DC, GPIO_PIN_RESET);
}

/** @brief RST 置高 */
void st7789_port_reset_set(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_RST_PORT, ST7789_PIN_RST, GPIO_PIN_SET);
}

/** @brief RST 置低 */
void st7789_port_reset_clr(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_RST_PORT, ST7789_PIN_RST, GPIO_PIN_RESET);
}

/** @brief 打开背光（PB8 低电平） */
void st7789_port_backlight_on(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_BL_PORT, ST7789_PIN_BL, GPIO_PIN_RESET);
}

/** @brief 关闭背光（PB8 高电平） */
void st7789_port_backlight_off(void)
{
    HAL_GPIO_WritePin(ST7789_PIN_BL_PORT, ST7789_PIN_BL, GPIO_PIN_SET);
}

/**
 * @brief  等待 SPI 发送彻底完成
 * @note   最后一个字节写入 DR 后 BSY 尚未立即置位，直接查 BSY 会误判完成，
 *         导致 CS/DC 在字节还没移出时就被改动；必须先等 TXE 再等 BSY 清零
 */
static void spi_wait_idle(void)
{
    uint32_t timeout = ST7789_SPI_TIMEOUT;
    while ((SPI1->SR & SPI_SR_TXE) == 0U) {
        if (--timeout == 0U) {
            return;
        }
    }
    timeout = ST7789_SPI_TIMEOUT;
    while ((SPI1->SR & SPI_SR_BSY) != 0U) {
        if (--timeout == 0U) {
            break;
        }
    }
}

/** @brief 轮询发送一个字节 */
static void spi_tx_poll(const uint8_t *data, size_t len)
{
    for (size_t i = 0U; i < len; i++) {
        uint32_t timeout = ST7789_SPI_TIMEOUT;
        while ((SPI1->SR & SPI_SR_TXE) == 0U) {
            if (--timeout == 0U) {
                return;
            }
        }
        *(__IO uint8_t *)&SPI1->DR = data[i];
    }
    spi_wait_idle();
}

/**
 * @brief  通过 SPI1 发送一段数据
 * @param  data  待发送数据
 * @param  len   字节数，0 直接返回
 * @note   短数据轮询发送，长数据走 DMA2 Stream3（减少 CPU 占用），均阻塞到完成
 *         不控制 CS，CS 由调用方通过 select/unselect 控制，以便长数据在 CS 保持低电平时连续发送
 */
void st7789_port_spi_tx(const uint8_t *data, size_t len)
{
    if (len == 0U) {
        return;
    }

    if (len < 8U) {
        spi_tx_poll(data, len);
    } else {
        DMA2_Stream3->CR &= ~DMA_SxCR_EN;
        while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0U) {
        }
        DMA2->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                    | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
        DMA2_Stream3->M0AR = (uint32_t)data;
        DMA2_Stream3->NDTR = (uint32_t)len;
        DMA2_Stream3->CR |= DMA_SxCR_EN;
        {
            uint32_t timeout = ST7789_SPI_TIMEOUT;
            while ((DMA2->LISR & DMA_LISR_TCIF3) == 0U) {
                if (--timeout == 0U) {
                    break;
                }
            }
        }
        DMA2->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3
                    | DMA_LIFCR_CDMEIF3 | DMA_LIFCR_CFEIF3;
        spi_wait_idle();
        /* 丢弃可能置位的溢出标志，避免影响后续判断 */
        (void)SPI1->DR;
        (void)SPI1->SR;
    }
}
