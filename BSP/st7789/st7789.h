/**
 * @file     st7789.h
 * @brief    ST7789 240x320 SPI TFT 屏幕驱动（绘图 / 文本 / 数值 / 进度条）
 * @author   fffer
 * @date     2026-12-19
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     移植自 LCKFB Factory 示例，去掉 RT-Thread 依赖改为裸机版本
 *           SPI1 42MHz，SPI 数据为 RGB565 大端字节流
 *           fill_rect / draw_char 使用约 1KB 栈缓冲，请确保调用任务栈足够
 */

#ifndef __ST7789_H__
#define __ST7789_H__

#include <stdint.h>
#include <stddef.h>

/*================ 配置宏 ================*/
#ifndef ST7789_CFG_DEFAULT_WIDTH
#define ST7789_CFG_DEFAULT_WIDTH   240
#endif

#ifndef ST7789_CFG_DEFAULT_HEIGHT
#define ST7789_CFG_DEFAULT_HEIGHT  320
#endif

#ifndef ST7789_CFG_X_OFFSET
#define ST7789_CFG_X_OFFSET        0
#endif

#ifndef ST7789_CFG_Y_OFFSET
#define ST7789_CFG_Y_OFFSET        0
#endif

/*================ 方向枚举 ================*/
typedef enum
{
    ST7789_DIR_PORTRAIT_0   = 0,
    ST7789_DIR_LANDSCAPE_90 = 1,
    ST7789_DIR_PORTRAIT_180 = 2,
    ST7789_DIR_LANDSCAPE_270= 3
} st7789_dir_t;

/*================ 颜色定义 (RGB565) ================*/
#define ST7789_COLOR_WHITE     0xFFFF
#define ST7789_COLOR_BLACK     0x0000
#define ST7789_COLOR_BLUE      0x001F
#define ST7789_COLOR_BRED      0xF81F
#define ST7789_COLOR_GRED      0xFFE0
#define ST7789_COLOR_GBLUE     0x07FF
#define ST7789_COLOR_RED       0xF800
#define ST7789_COLOR_MAGENTA   0xF81F
#define ST7789_COLOR_GREEN     0x07E0
#define ST7789_COLOR_CYAN      0x7FFF
#define ST7789_COLOR_YELLOW    0xFFE0
#define ST7789_COLOR_GRAY      0x8430
#define ST7789_COLOR_ORANGE    0xFD20
#define ST7789_COLOR_PINK      0xF8B2
#define ST7789_COLOR_PURPLE    0x8010
#define ST7789_COLOR_BROWN     0xA145
#define ST7789_COLOR_DARKBLUE  0x01CF
#define ST7789_COLOR_LIGHTBLUE 0x7D7C

/*================ 对外 API ================*/
/**
 * @brief  初始化 ST7789 并清屏为黑色
 * @return 0 成功
 * @warning 会占用 PA5/PB5/PD14/PE1/PE14/PB8、SPI1、DMA2 Stream3 Channel3
 */
int st7789_init(void);

/**
 * @brief  设置显示方向
 * @param  dir  方向，见 st7789_dir_t
 * @note   切换后 st7789_width()/height() 返回对应方向的宽高
 */
void st7789_set_direction(st7789_dir_t dir);

/**
 * @brief  全屏填充
 * @param  color  RGB565 颜色
 */
void st7789_clear(uint16_t color);

/**
 * @brief  绘制单个像素
 * @param  x      列坐标，0 ~ width-1
 * @param  y      行坐标，0 ~ height-1
 * @param  color  RGB565 颜色
 */
void st7789_draw_pixel(uint16_t x, uint16_t y, uint16_t color);

/**
 * @brief  填充矩形（含端点）
 * @param  x0 y0 x1 y1  矩形左上/右下坐标，超出屏幕范围自动裁剪
 * @param  color         RGB565 颜色
 */
void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);

/**
 * @brief  绘制直线（Bresenham）
 * @param  x0 y0 x1 y1  端点坐标
 * @param  color         RGB565 颜色
 */
void st7789_draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);

/**
 * @brief  绘制 RGB565 位图
 * @param  x y    左上角坐标
 * @param  w h    位图宽高
 * @param  data   位图数据，必须为大端字节序（先高字节）
 */
void st7789_draw_bitmap565(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t *data);

/**
 * @brief  显示单个 ASCII 字符
 * @param  x y    左上角坐标
 * @param  c      字符，0x20~0x7E，其它按 '?' 处理
 * @param  color  前景色
 * @param  bg     背景色
 * @param  scale  放大倍数，1~4
 */
void st7789_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg, uint8_t scale);

/**
 * @brief  显示 ASCII 字符串（不解析中文）
 * @param  x y    左上角坐标
 * @param  str    字符串
 * @param  color  前景色
 * @param  bg     背景色
 * @param  scale  放大倍数，1~4
 * @note   到达行尾自动换行
 */
void st7789_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg, uint8_t scale);

/**
 * @brief  显示整数
 * @param  x y    左上角坐标
 * @param  num    数值
 * @param  len    最少显示位数，不足补 0（如 len=3 num=5 -> "005"）
 * @param  color  前景色
 * @param  bg     背景色
 * @param  scale  放大倍数
 */
void st7789_show_int(uint16_t x, uint16_t y, int32_t num, uint8_t len, uint16_t color, uint16_t bg, uint8_t scale);

/**
 * @brief  显示浮点数
 * @param  x y    左上角坐标
 * @param  num    数值
 * @param  len    整数部分最少位数
 * @param  frac   小数位数
 * @param  color  前景色
 * @param  bg     背景色
 * @param  scale  放大倍数
 */
void st7789_show_float(uint16_t x, uint16_t y, float num, uint8_t len, uint8_t frac, uint16_t color, uint16_t bg, uint8_t scale);

/**
 * @brief  绘制进度条外框（调用一次即可）
 * @param  x y w h  外框左上角坐标及宽高
 * @param  color    边框颜色
 */
void st7789_draw_progress_bar_border(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/**
 * @brief  增量更新进度条（只刷新变化区间）
 * @param  x y w h           进度条外框位置和尺寸（与绘制外框时一致）
 * @param  last_percent      上次百分比，0~100
 * @param  now_percent       本次百分比，0~100
 * @param  f_color           前景色
 * @param  b_color           背景色
 */
void st7789_update_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                uint8_t last_percent, uint8_t now_percent,
                                uint16_t f_color, uint16_t b_color);

/**
 * @brief  一次性显示固定进度条
 * @param  x y w h  进度条左上角坐标及宽高
 * @param  percent  百分比，0~100
 * @param  f_color  前景色
 * @param  b_color  背景色
 */
void st7789_show_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t percent, uint16_t f_color, uint16_t b_color);

/** @brief 当前方向下的屏幕宽度（像素） */
uint16_t st7789_width(void);
/** @brief 当前方向下的屏幕高度（像素） */
uint16_t st7789_height(void);

/**
 * @brief  打开背光（PB8 输出低电平）
 * @note   只控制背光，不影响 LCD 显存内容与 SPI 状态
 */
void st7789_backlight_on(void);

/**
 * @brief  关闭背光（PB8 输出高电平）
 * @note   只关背光，ST7789 仍上电并保留显存内容；再次开背光即可恢复显示
 */
void st7789_backlight_off(void);

/** @brief 综合演示：文本、数值、进度条、色块 @note 阻塞数秒 */
void st7789_demo(void);

#endif /* __ST7789_H__ */
