/**
 * @file     st7789.c
 * @brief    ST7789 240x320 SPI TFT 屏幕驱动实现
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     移植自 LCKFB Factory 示例（逻辑不变，端口层换为 STM32 HAL 裸机）
 *           RGB565 颜色统一经 SWAP_BYTES 转成大端字节流发送
 *           内部维护 s_lcd 宽高与方向，坐标越界自动裁剪
 */

#include "st7789.h"
#include "st7789_port.h"
#include "st7789_font.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*=================== 内部命令定义 ===================*/
#define ST7789_CMD_COL_ADDR_SET            0x2A
#define ST7789_CMD_ROW_ADDR_SET            0x2B
#define ST7789_CMD_MEMORY_WRITE            0x2C
#define ST7789_CMD_MEMORY_DATA_ACCESS_CTRL 0x36
#define ST7789_CMD_INTERFACE_PIXEL_FORMAT  0x3A
#define ST7789_CMD_SLEEP_OUT               0x11
#define ST7789_CMD_DISPLAY_ON              0x29

#define ST7789_BGR_BIT                      0x00

typedef struct
{
    uint16_t width;
    uint16_t height;
    st7789_dir_t dir;
} st7789_dev_t;

static st7789_dev_t s_lcd =
{
    .width  = ST7789_CFG_DEFAULT_WIDTH,
    .height = ST7789_CFG_DEFAULT_HEIGHT,
    .dir    = ST7789_DIR_PORTRAIT_0
};

/** @brief 颜色高低字节交换：MCU 小端，ST7789 需要先收高字节 */
#define SWAP_BYTES(color) ((uint16_t)(((color) >> 8) | ((color) << 8)))

/*=================== 底层写命令/数据 ===================*/
/** @brief 写 8 位命令（DC 低） */
static void st7789_write_cmd(uint8_t cmd)
{
    st7789_port_select();
    st7789_port_dc_clr();
    st7789_port_spi_tx(&cmd, 1U);
    st7789_port_dc_set();
    st7789_port_unselect();
}

/** @brief 写 8 位数据（DC 高） */
static void st7789_write_data8(uint8_t data)
{
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(&data, 1U);
    st7789_port_unselect();
}

/** @brief 写 16 位数据，先高字节后低字节 */
static void st7789_write_data16(uint16_t data)
{
    uint8_t buf[2] = { (uint8_t)(data >> 8), (uint8_t)(data & 0xFFU) };
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(buf, 2U);
    st7789_port_unselect();
}

/** @brief 写一段数据（DC 高） */
static void st7789_write_datas(const uint8_t *data, size_t len)
{
    if (len == 0U) {
        return;
    }
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(data, len);
    st7789_port_unselect();
}

/*=================== 复位与初始化序列 ===================*/
/** @brief 硬件复位：拉低 50ms 后拉高，等待 120ms */
static void st7789_reset(void)
{
    st7789_port_reset_clr();
    st7789_port_delay_ms(50);
    st7789_port_reset_set();
    st7789_port_delay_ms(120);
}

/** @brief 写入 ST7789 初始化寄存器序列 */
static void st7789_reg_init(void)
{
    st7789_write_cmd(ST7789_CMD_INTERFACE_PIXEL_FORMAT);
    st7789_write_data8(0x05); /* RGB565 */

    st7789_write_cmd(0xB2);
    {
        uint8_t seq[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0xB7); st7789_write_data8(0x35);
    st7789_write_cmd(0xBB); st7789_write_data8(0x32);
    st7789_write_cmd(0xC2); st7789_write_data8(0x01);
    st7789_write_cmd(0xC3); st7789_write_data8(0x15);
    st7789_write_cmd(0xC4); st7789_write_data8(0x20);
    st7789_write_cmd(0xC6); st7789_write_data8(0x0F);

    st7789_write_cmd(0xD0);
    {
        uint8_t seq[] = {0xA4, 0xA1};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0xE0);
    {
        uint8_t seq[] = {0xD0, 0x08, 0x0E, 0x09, 0x09, 0x05, 0x31, 0x33,
                         0x48, 0x17, 0x14, 0x15, 0x31, 0x34};
        st7789_write_datas(seq, sizeof(seq));
    }
    st7789_write_cmd(0xE1);
    {
        uint8_t seq[] = {0xD0, 0x08, 0x0E, 0x09, 0x09, 0x15, 0x31, 0x33,
                         0x48, 0x17, 0x14, 0x15, 0x31, 0x34};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0x21); /* 开启反显 */
    st7789_write_cmd(ST7789_CMD_DISPLAY_ON);
    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);
}

/*=================== 核心功能函数 ===================*/
/** @brief 设置显示方向并更新内部宽高 */
void st7789_set_direction(st7789_dir_t dir)
{
    s_lcd.dir = dir;
    st7789_write_cmd(ST7789_CMD_MEMORY_DATA_ACCESS_CTRL);

    switch (dir) {
    case ST7789_DIR_PORTRAIT_0:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x00U | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_LANDSCAPE_90:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xC0U | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_PORTRAIT_180:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x70U | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_LANDSCAPE_270:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xA0U | ST7789_BGR_BIT);
        break;
    default:
        break;
    }
}

/** @brief 设置绘图窗口并写入显存写命令，窗口含端点 */
static void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint16_t xs = x0 + ST7789_CFG_X_OFFSET;
    uint16_t xe = x1 + ST7789_CFG_X_OFFSET;
    uint16_t ys = y0 + ST7789_CFG_Y_OFFSET;
    uint16_t ye = y1 + ST7789_CFG_Y_OFFSET;

    st7789_write_cmd(ST7789_CMD_COL_ADDR_SET);
    st7789_write_data8((uint8_t)(xs >> 8)); st7789_write_data8((uint8_t)(xs & 0xFFU));
    st7789_write_data8((uint8_t)(xe >> 8)); st7789_write_data8((uint8_t)(xe & 0xFFU));

    st7789_write_cmd(ST7789_CMD_ROW_ADDR_SET);
    st7789_write_data8((uint8_t)(ys >> 8)); st7789_write_data8((uint8_t)(ys & 0xFFU));
    st7789_write_data8((uint8_t)(ye >> 8)); st7789_write_data8((uint8_t)(ye & 0xFFU));

    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);
}

/** @brief 填充矩形（含端点），分块发送 */
void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    if (x0 > x1 || y0 > y1) {
        return;
    }
    if (x0 >= s_lcd.width || y0 >= s_lcd.height) {
        return;
    }
    if (x1 >= s_lcd.width) {
        x1 = (uint16_t)(s_lcd.width - 1U);
    }
    if (y1 >= s_lcd.height) {
        y1 = (uint16_t)(s_lcd.height - 1U);
    }

    st7789_set_window(x0, y0, x1, y1);

    uint32_t pixels = (uint32_t)(x1 - x0 + 1U) * (uint32_t)(y1 - y0 + 1U);
    uint16_t buffer[512];
    const uint32_t block_size = 512U;
    uint16_t color_swapped = SWAP_BYTES(color);

    for (uint32_t i = 0U; i < block_size; i++) {
        buffer[i] = color_swapped;
    }

    /* 整块矩形保持 CS 低电平连续写入，避免分块间拉高 CS 中断显存写入 */
    st7789_port_select();
    st7789_port_dc_set();
    while (pixels > block_size) {
        st7789_port_spi_tx((const uint8_t *)buffer, (size_t)block_size * 2U);
        pixels -= block_size;
    }
    /* 尾部不足一整块时按像素数发送 */
    if (pixels > 0U) {
        st7789_port_spi_tx((const uint8_t *)buffer, (size_t)pixels * 2U);
    }
    st7789_port_unselect();
}

/** @brief 全屏填充 */
void st7789_clear(uint16_t color)
{
    st7789_fill_rect(0U, 0U, (uint16_t)(s_lcd.width - 1U), (uint16_t)(s_lcd.height - 1U), color);
}

/** @brief 绘制单个像素 */
void st7789_draw_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= s_lcd.width || y >= s_lcd.height) {
        return;
    }
    st7789_set_window(x, y, x, y);
    st7789_write_data16(color);
}

/** @brief 绘制直线（Bresenham 算法） */
void st7789_draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    int16_t dx = (int16_t)abs((int)x1 - (int)x0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (int16_t)-abs((int)y1 - (int)y0);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = (int16_t)(dx + dy);
    int16_t e2;

    for (;;) {
        st7789_draw_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        e2 = (int16_t)(2 * err);
        if (e2 >= dy) {
            err = (int16_t)(err + dy);
            x0 = (uint16_t)((int32_t)x0 + sx);
        }
        if (e2 <= dx) {
            err = (int16_t)(err + dx);
            y0 = (uint16_t)((int32_t)y0 + sy);
        }
    }
}

/** @brief 绘制 RGB565 位图（数据为大端字节序） */
void st7789_draw_bitmap565(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t *data)
{
    if (x + w > s_lcd.width || y + h > s_lcd.height) {
        return;
    }
    st7789_set_window(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U));
    st7789_write_datas(data, (size_t)w * (size_t)h * 2U);
}

/** @brief 初始化 ST7789 并清屏为黑色 */
int st7789_init(void)
{
    st7789_port_init();

    st7789_port_backlight_off();
    st7789_reset();
    st7789_write_cmd(ST7789_CMD_SLEEP_OUT);
    st7789_port_delay_ms(200);

    st7789_set_direction(ST7789_DIR_PORTRAIT_0);
    st7789_reg_init();
    st7789_clear(ST7789_COLOR_BLACK);
    st7789_port_backlight_on();

    return 0;
}

/** @brief 获取当前宽度 */
uint16_t st7789_width(void) { return s_lcd.width; }
/** @brief 获取当前高度 */
uint16_t st7789_height(void) { return s_lcd.height; }
/** @brief 打开背光 */
void st7789_backlight_on(void) { st7789_port_backlight_on(); }
/** @brief 关闭背光 */
void st7789_backlight_off(void) { st7789_port_backlight_off(); }

/*=================== 字符/图形逻辑 ===================*/
/** @brief 显示单个 ASCII 字符（5x7 字库，可放大 1~4 倍） */
void st7789_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg, uint8_t scale)
{
    if (x >= s_lcd.width || y >= s_lcd.height) {
        return;
    }
    if (c < 0x20 || c > 0x7E) {
        c = '?';
    }
    if (scale == 0U || scale > 4U) {
        return;
    }

    const uint8_t font_w = 5U;
    const uint8_t font_h = 7U;
    uint16_t real_w = (uint16_t)(font_w * scale);
    uint16_t real_h = (uint16_t)(font_h * scale);

    static uint16_t buffer[20U * 28U]; /* max scale=4 */
    const uint8_t *glyph = st7789_font5x7[c - 0x20];
    uint32_t index = 0U;

    uint16_t color_swapped = SWAP_BYTES(color);
    uint16_t bg_swapped    = SWAP_BYTES(bg);

    for (uint16_t r = 0U; r < font_h; r++) {
        for (uint8_t sy = 0U; sy < scale; sy++) {
            for (uint16_t col = 0U; col < font_w; col++) {
                uint8_t pixel_on = (glyph[col] >> r) & 0x01U;
                uint16_t draw_color = pixel_on ? color_swapped : bg_swapped;
                for (uint8_t sx = 0U; sx < scale; sx++) {
                    buffer[index++] = draw_color;
                }
            }
        }
    }

    st7789_set_window(x, y, (uint16_t)(x + real_w - 1U), (uint16_t)(y + real_h - 1U));
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx((const uint8_t *)buffer, (size_t)index * 2U);
    st7789_port_unselect();
}

/** @brief 显示 ASCII 字符串，行尾自动换行 */
void st7789_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg, uint8_t scale)
{
    while (*str) {
        if (x + 6U * scale >= s_lcd.width) {
            x = 0U;
            y = (uint16_t)(y + 8U * scale);
            if (y >= s_lcd.height) {
                break;
            }
        }

        st7789_draw_char(x, y, *str++, color, bg, scale);

        if (bg != color) {
            st7789_fill_rect((uint16_t)(x + 5U * scale), y,
                             (uint16_t)(x + 6U * scale - 1U), (uint16_t)(y + 7U * scale - 1U), bg);
        }
        x = (uint16_t)(x + 6U * scale);
    }
}

/** @brief 显示整数，len 为最少位数，不足补 0 */
void st7789_show_int(uint16_t x, uint16_t y, int32_t num, uint8_t len, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[16];
    char fmt[8];
    if (len > 15U) {
        len = 15U;
    }
    sprintf(fmt, "%%0%dd", len);
    sprintf(buf, fmt, (int)num);
    st7789_draw_string(x, y, buf, color, bg, scale);
}

/** @brief 显示浮点数，len 为整数部分最少位数，frac 为小数位数 */
void st7789_show_float(uint16_t x, uint16_t y, float num, uint8_t len, uint8_t frac, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[20];
    char fmt[10];
    if (len > 10U) {
        len = 10U;
    }
    if (frac > 6U) {
        frac = 6U;
    }
    sprintf(fmt, "%%0%d.%df", len + frac + 1U, frac);
    snprintf(buf, sizeof(buf), fmt, (double)num);
    st7789_draw_string(x, y, buf, color, bg, scale);
}

/** @brief 绘制进度条外框 */
void st7789_draw_progress_bar_border(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    st7789_draw_line(x, y, (uint16_t)(x + w), y, color);
    st7789_draw_line(x, (uint16_t)(y + h), (uint16_t)(x + w), (uint16_t)(y + h), color);
    st7789_draw_line(x, y, x, (uint16_t)(y + h), color);
    st7789_draw_line((uint16_t)(x + w), y, (uint16_t)(x + w), (uint16_t)(y + h), color);
}

/** @brief 增量更新进度条，只刷新变化区间 */
void st7789_update_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                uint8_t last_percent, uint8_t now_percent,
                                uint16_t f_color, uint16_t b_color)
{
    if (now_percent > 100U) {
        now_percent = 100U;
    }
    if (last_percent > 100U) {
        last_percent = 100U;
    }
    if (now_percent == last_percent) {
        return;
    }
    if (w < 5U || h < 5U) {
        return;
    }

    uint16_t inner_x = (uint16_t)(x + 2U);
    uint16_t inner_y = (uint16_t)(y + 2U);
    uint16_t inner_w = (uint16_t)(w - 4U);
    uint16_t inner_h = (uint16_t)(h - 4U);

    uint16_t last_bar_w = (uint16_t)((uint32_t)inner_w * last_percent / 100U);
    uint16_t now_bar_w  = (uint16_t)((uint32_t)inner_w * now_percent / 100U);

    if (now_percent > last_percent) {
        if (now_bar_w > last_bar_w) {
            st7789_fill_rect((uint16_t)(inner_x + last_bar_w), inner_y,
                             (uint16_t)(inner_x + now_bar_w - 1U), (uint16_t)(inner_y + inner_h - 1U),
                             f_color);
        }
    } else {
        if (last_bar_w > now_bar_w) {
            st7789_fill_rect((uint16_t)(inner_x + now_bar_w), inner_y,
                             (uint16_t)(inner_x + last_bar_w - 1U), (uint16_t)(inner_y + inner_h - 1U),
                             b_color);
        }
    }
}

/** @brief 一次性显示固定进度条 */
void st7789_show_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t percent, uint16_t f_color, uint16_t b_color)
{
    if (percent > 100U) {
        percent = 100U;
    }
    if (w < 5U || h < 5U) {
        return;
    }
    uint16_t inner_x = (uint16_t)(x + 2U);
    uint16_t inner_y = (uint16_t)(y + 2U);
    uint16_t inner_w = (uint16_t)(w - 4U);
    uint16_t inner_h = (uint16_t)(h - 4U);

    st7789_fill_rect(inner_x, inner_y,
                     (uint16_t)(inner_x + inner_w - 1U), (uint16_t)(inner_y + inner_h - 1U), b_color);
    uint16_t bar_w = (uint16_t)((uint32_t)inner_w * percent / 100U);
    if (bar_w > 0U) {
        st7789_fill_rect(inner_x, inner_y,
                         (uint16_t)(inner_x + bar_w - 1U), (uint16_t)(inner_y + inner_h - 1U), f_color);
    }
}

/** @brief 综合演示：文本、数值、进度条与色块 */
void st7789_demo(void)
{
    st7789_clear(ST7789_COLOR_BLACK);

    /* 1. 文本与数值显示测试 */
    st7789_draw_string(10, 10, "LCKFB 2.0 in screen", ST7789_COLOR_YELLOW, ST7789_COLOR_BLACK, 2);

    st7789_draw_string(10, 50, "Int:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_int(70, 50, 1024, 4, ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, 2);

    st7789_draw_string(10, 80, "Flt:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_float(70, 80, 3.14159f, 1, 4, ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);

    /* 步骤 1: 预先绘制空边框（只画一次） */
    st7789_draw_progress_bar_border(10, 140, 220, 20, ST7789_COLOR_BLUE);

    uint8_t current_p = 0U;
    for (int i = 0; i <= 100; i++) {
        st7789_update_progress_bar(10, 140, 220, 20, current_p, (uint8_t)i,
                                   ST7789_COLOR_BLUE, ST7789_COLOR_BLACK);
        st7789_show_int(180, 120, i, 3, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        st7789_draw_char(220, 120, '%', ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        current_p = (uint8_t)i;
        st7789_port_delay_ms(20);
    }

    st7789_port_delay_ms(1000);

    /* 测试刷屏性能 */
    const uint16_t colors[] = {
        ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, ST7789_COLOR_BLUE, ST7789_COLOR_RED,
        ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, ST7789_COLOR_CYAN, ST7789_COLOR_MAGENTA,
        ST7789_COLOR_GREEN, ST7789_COLOR_YELLOW, ST7789_COLOR_GRAY, ST7789_COLOR_ORANGE
    };
    for (uint32_t i = 0U; i < sizeof(colors) / sizeof(colors[0]); i++) {
        st7789_fill_rect(20, 180, 220, 300, colors[i]);
        st7789_port_delay_ms(100);
    }
    st7789_port_delay_ms(500);
}
