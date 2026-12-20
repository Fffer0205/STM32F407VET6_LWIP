/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "lwip.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "TcpClient.h"
#include "TcpServer.h"
#include "HttpdApp.h"
#include "lan8742.h"
#include "BoardLed.h"
#include "Ws2812.h"
#include "st7789.h"
#include "aht20.h"
#include "ft6x36.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint32_t g_hex_send_timer = 0;
static int g_hex_count = 0;

/* ====== 网络诊断（ping 不通时用，定位完可以把这段删掉） ====== */
extern struct netif gnetif;                 /* lwip.c */
extern ETH_HandleTypeDef heth;              /* ethernetif.c */
extern lan8742_Object_t LAN8742;            /* ethernetif.c */
extern volatile uint32_t g_eth_rx_frames;   /* ethernetif.c：收到的以太网帧数 */
extern volatile uint32_t g_eth_tx_frames;   /* ethernetif.c：成功发出的帧数 */
extern volatile uint32_t g_eth_tx_err;      /* ethernetif.c：发送失败的次数 */
extern volatile uint32_t g_eth_tx_err_timeout;
extern volatile uint32_t g_eth_tx_err_busy;
extern volatile uint32_t g_eth_tx_err_dma;
extern volatile uint32_t g_eth_tx_err_other;
extern volatile uint32_t g_eth_tx_first_ec;
extern volatile uint32_t g_eth_tx_first_nbuf;
extern volatile uint32_t g_eth_tx_first_addr[ETH_TX_DESC_CNT];
extern volatile uint32_t g_eth_tx_first_len[ETH_TX_DESC_CNT];
extern volatile uint32_t g_eth_tx_last_ec;
extern volatile uint32_t g_eth_tx_last_nbuf;
extern volatile uint32_t g_eth_tx_last_addr[ETH_TX_DESC_CNT];
extern volatile uint32_t g_eth_tx_last_len[ETH_TX_DESC_CNT];
extern volatile uint32_t g_eth_tx_ok_nbuf;
extern volatile uint32_t g_eth_tx_ok_addr[ETH_TX_DESC_CNT];
extern volatile uint32_t g_eth_tx_ok_len[ETH_TX_DESC_CNT];
extern ETH_DMADescTypeDef DMARxDscrTab[ETH_RX_DESC_CNT]; /* ethernetif.c：RX DMA 描述符 */

static uint32_t g_net_dbg_timer = 0;

/* PCA9555 板载 LED（IO1_0~IO1_7）演示：全灭 -> 全亮 -> 流水灯 */
static const uint8_t g_led_patterns[] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80,   /* 从左到右 */
    0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01          /* 从右到左（不含两端） */
};
static uint32_t g_led_timer = 0;
static uint8_t g_led_phase = 0;    /* 0 全灭 / 1 全亮 / 2 流水 */
static uint8_t g_led_step = 0;     /* 流水灯当前步 */
static uint8_t g_led_ready = 0;

/* WS2812 灯效演示 */
static uint8_t g_ws_ready = 0;

/* ST7789 状态屏 */
static uint8_t g_lcd_ready = 0;
static uint32_t g_lcd_timer = 0;

/* 触摸唤醒背光（FT6x36，PD10/PE13 软件 I2C） */
#define SCREEN_IDLE_OFF_MS   10000U   /* 无触摸后自动熄屏的时间，单位 ms */
#define TOUCH_POLL_MS        50U      /* 触摸轮询周期，单位 ms */
static uint8_t g_touch_ready = 0;
static uint8_t g_screen_on = 1;       /* 背光状态：1 亮 / 0 灭 */
static uint8_t g_touch_was_down = 0;  /* 上一次轮询是否处于按下，仅用于串口打印边沿 */
static uint32_t g_touch_timer = 0;
static uint32_t g_screen_active_timer = 0;  /* 最近一次触摸时间，用于无操作熄屏 */

/* AHT20-F 温湿度传感器（PB6/PB7 软件 I2C，地址 0x38） */
#define AHT20_POLL_MS   2000U   /* 温湿度采样周期，单位 ms */
static aht20_data_t g_aht_data = {0.0f, 0.0f};
static uint8_t g_aht_ready = 0;
static uint8_t g_aht_ok = 0;
static uint32_t g_aht_timer = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ST7789 状态屏：静态部分（标题栏、标签、分隔线、IP），只画一次 */
static void lcd_draw_static(void)
{
    extern struct netif gnetif;
    char ip[20];

    st7789_clear(ST7789_COLOR_BLACK);

    /* 顶部标题栏 */
    st7789_fill_rect(0, 0, 239, 35, ST7789_COLOR_DARKBLUE);
    st7789_draw_string(36, 10, "STM32F407 LWIP", ST7789_COLOR_WHITE, ST7789_COLOR_DARKBLUE, 2);

    /* IP 地址 */
    st7789_draw_string(60, 48, "IP ADDRESS", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    snprintf(ip, sizeof(ip), "%s", ip4addr_ntoa(netif_ip4_addr(&gnetif)));
    st7789_draw_string((uint16_t)((240U - strlen(ip) * 12U) / 2U), 78, ip,
                       ST7789_COLOR_YELLOW, ST7789_COLOR_BLACK, 2);

    /* 分隔线 */
    st7789_draw_line(20, 112, 220, 112, ST7789_COLOR_GRAY);

    /* 标签 */
    st7789_draw_string(20, 128, "LINK:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(20, 160, "RX:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(20, 192, "TX:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(20, 224, "UP:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(184, 224, "s", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);

    /* 温湿度区 */
    st7789_draw_line(20, 252, 220, 252, ST7789_COLOR_GRAY);
    st7789_draw_string(20, 262, "TEMP:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(164, 262, "C", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(20, 292, "HUMI:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(164, 292, "%", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
}

/* ST7789 状态屏：动态部分，每秒刷新一次（定宽数字，不会留残影） */
static void lcd_update_status(void)
{
    extern struct netif gnetif;

    if (netif_is_link_up(&gnetif)) {
        st7789_draw_string(100, 128, "UP  ", ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, 2);
    } else {
        st7789_draw_string(100, 128, "DOWN", ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);
    }
    st7789_show_int(80, 160, (int32_t)g_eth_rx_frames, 8, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_int(80, 192, (int32_t)g_eth_tx_frames, 8, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_int(80, 224, (int32_t)(HAL_GetTick() / 1000U), 8, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);

    /* 显示主循环采样好的温湿度（失败显示 "--.-"） */
    if (g_aht_ok) {
        st7789_show_float(92, 262, g_aht_data.temperature, 2, 1, ST7789_COLOR_ORANGE, ST7789_COLOR_BLACK, 2);
        st7789_show_float(92, 292, g_aht_data.humidity, 2, 1, ST7789_COLOR_LIGHTBLUE, ST7789_COLOR_BLACK, 2);
    } else {
        st7789_draw_string(92, 262, "--.-", ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);
        st7789_draw_string(92, 292, "--.-", ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);
    }
}

/* TCP Client 接收回调：在这里解析收到的命令/数据 */
static void on_client_rx(const uint8_t *data, uint16_t len)
{
    (void)data;
    printf("Main: client RX cb len=%u\r\n", len);
}

/* TCP Server 接收回调：slot 指明是哪个客户端发的 */
static void on_server_rx(int slot, const uint8_t *data, uint16_t len)
{
    (void)data;
    printf("Main: server RX cb slot=%d len=%u\r\n", slot, len);
}

/* 网络状态摘要：正常时每 5 秒一行；发送失败时才额外打印细节。
 *   link=0                    -> 物理链路没起来（PHY/时钟/网线）
 *   link=1, rx 不增长          -> 帧没进 MCU（RX 通路/DMA）
 *   rx 增长, tx 不增长          -> 收到了但没回（lwIP 处理/发送通路）
 *   err 增长                   -> ETH DMA 发不出去，看下一行细节
 * 注意：读 DMASR 会清掉 RU/OVR/RBUS/FBES 等锁存位，所以只低频读。
 */
static void net_debug_print(void)
{
    static uint32_t s_last_tx_err = 0;

    uint32_t own_mask = 0;
    for (uint32_t i = 0; i < ETH_RX_DESC_CNT; i++) {
      if ((DMARxDscrTab[i].DESC0 & ETH_DMARXDESC_OWN) == 0U) {
        own_mask |= (1UL << i);
      }
    }

    printf("[NET] link=%d ip=%s rx=%lu tx=%lu err=%lu DMASR=0x%08lX own=0x%lX\r\n",
           netif_is_link_up(&gnetif), ip4addr_ntoa(netif_ip4_addr(&gnetif)),
           (unsigned long)g_eth_rx_frames, (unsigned long)g_eth_tx_frames,
           (unsigned long)g_eth_tx_err,
           (unsigned long)ETH->DMASR, (unsigned long)own_mask);

    /* 只在失败次数变化时打印细节，正常时保持安静 */
    if (g_eth_tx_err != s_last_tx_err) {
      s_last_tx_err = g_eth_tx_err;

      /* tmo=等 DMA 完成超时  busy=描述符仍被 DMA 占用  dma=致命总线错误 */
      printf("[NET] txerr: tmo=%lu busy=%lu dma=%lu oth=%lu gstate=%lu\r\n",
             (unsigned long)g_eth_tx_err_timeout,
             (unsigned long)g_eth_tx_err_busy,
             (unsigned long)g_eth_tx_err_dma,
             (unsigned long)g_eth_tx_err_other,
             (unsigned long)heth.gState);
      /* 第一次/最后一次失败帧的缓冲区：地址落在 0x0800xxxx(flash) 或 0x1000xxxx(CCM) 要警惕 */
      printf("[NET] txfirst: ec=0x%lX nbuf=%lu [%08lX/%lu] [%08lX/%lu]\r\n",
             (unsigned long)g_eth_tx_first_ec, (unsigned long)g_eth_tx_first_nbuf,
             (unsigned long)g_eth_tx_first_addr[0], (unsigned long)g_eth_tx_first_len[0],
             (unsigned long)g_eth_tx_first_addr[1], (unsigned long)g_eth_tx_first_len[1]);
      printf("[NET] txlast : ec=0x%lX nbuf=%lu [%08lX/%lu] [%08lX/%lu]\r\n",
             (unsigned long)g_eth_tx_last_ec, (unsigned long)g_eth_tx_last_nbuf,
             (unsigned long)g_eth_tx_last_addr[0], (unsigned long)g_eth_tx_last_len[0],
             (unsigned long)g_eth_tx_last_addr[1], (unsigned long)g_eth_tx_last_len[1]);
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_LWIP_Init();
  /* USER CODE BEGIN 2 */
  extern struct netif gnetif;
  printf("\r\n========================================\r\n");
  printf("  STM32F407 LWIP TCP Test\r\n");
  printf("  IP: %s\r\n", ip4addr_ntoa(netif_ip4_addr(&gnetif)));
  printf("========================================\r\n\r\n");

  /* PCA9555 板载 LED 初始化（PB6/PB7 软件 I2C，地址 0x20） */
  if (board_led_init() == 0) {
    g_led_ready = 1;
    printf("PCA9555 ready, onboard LEDs on IO1_0~IO1_7\r\n");
  } else {
    printf("PCA9555 init failed (check PB6/PB7 / I2C bus)\r\n");
  }

  /* 板载 WS2812（LED13~LED15）：PA3/TIM5_CH4 + DMA，经 PCA9555 IO0_6 选通板载通路 */
  if (ws2812_init() == 0) {
    g_ws_ready = 1;
    ws2812_set_speed(10);
    ws2812_set_effect(EFFECT_RAINBOW);
    printf("WS2812 ready, LED13~LED15 rainbow\r\n");
  } else {
    printf("WS2812 switch failed (check PCA9555 IO0_6)\r\n");
  }

  /* AHT20-F 温湿度传感器（与 PCA9555 共用 PB6/PB7 软件 I2C，地址 0x38） */
  if (aht20_init() == AHT20_OK) {
    g_aht_ready = 1;
    printf("AHT20 ready\r\n");
    /* 上电先测一次，网页和屏幕尽快有数据 */
    if (aht20_read(&g_aht_data) == AHT20_OK) {
      g_aht_ok = 1U;
      g_aht_timer = HAL_GetTick();
      httpd_app_update_sensor(g_aht_data.temperature, g_aht_data.humidity, g_aht_timer, 1U);
    }
  } else {
    printf("AHT20 init failed (check wiring / I2C bus)\r\n");
  }

  /* ST7789 2.0寸屏幕（SPI1 + DMA2）：状态屏 */
  if (st7789_init() == 0) {
    lcd_draw_static();
    lcd_update_status();
    g_lcd_ready = 1;
    g_screen_active_timer = HAL_GetTick();
    printf("ST7789 ready\r\n");
  } else {
    printf("ST7789 init failed\r\n");
  }

  /* 电容触摸屏（FT6x36，PD10/PE13 软件 I2C）：触摸唤醒背光 */
  if (g_lcd_ready) {
    uint8_t touch_id = 0U;
    if (ft6x36_init() == FT6X36_OK) {
      g_touch_ready = 1;
      printf("FT6x36 ready, chip id=0x%02X\r\n", (ft6x36_read_id(&touch_id) == FT6X36_OK) ? touch_id : 0U);
    } else {
      printf("FT6x36 init failed (check touch FPC / I2C)\r\n");
    }
  }

  /* HTTP 服务器：访问 http://<IP>/ 打开网页，/led?state=toggle 控制 LED */
  httpd_app_init();

  tcp_server_init();
  tcp_server_set_rx_callback(on_server_rx);

  printf("\r\nWaiting 2s for network to stabilize...\r\n");
  HAL_Delay(2000);

  tcp_client_init();
  tcp_client_set_rx_callback(on_client_rx);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    MX_LWIP_Process();

    uint32_t now = HAL_GetTick();

    /* 每 5 秒打印一次网络状态摘要 */
    if (now - g_net_dbg_timer >= 5000) {
      g_net_dbg_timer = now;
      net_debug_print();
    }

    /* PCA9555 演示：全灭 500ms -> 全亮 500ms -> 流水灯 125ms/步 */
    if (g_led_ready) {
      if (g_led_phase == 0U && (now - g_led_timer >= 500U)) {
        g_led_timer = now;
        board_led_set_mask(0x00U);              /* 全灭 */
        g_led_phase = 1U;
      } else if (g_led_phase == 1U && (now - g_led_timer >= 500U)) {
        g_led_timer = now;
        board_led_set_mask(0xFFU);              /* 全亮 */
        g_led_phase = 2U;
        g_led_step = 0U;
      } else if (g_led_phase == 2U && (now - g_led_timer >= 125U)) {
        g_led_timer = now;
        board_led_set_mask(g_led_patterns[g_led_step]);   /* 单颗流水 */
        g_led_step++;
        if (g_led_step >= (uint8_t)(sizeof(g_led_patterns) / sizeof(g_led_patterns[0]))) {
          g_led_phase = 0U;
        }
      }
    }

    /* WS2812 灯效引擎：内部按 speed_ms 限速 */
    if (g_ws_ready) {
      ws2812_run_effect(now);
    }

    /* 触摸唤醒背光：触摸立即点亮并刷新；无触摸超时自动熄屏 */
    if (g_lcd_ready && (now - g_touch_timer >= TOUCH_POLL_MS)) {
      g_touch_timer = now;
      if (g_touch_ready) {
        ft6x36_touch_t t;
        int ret = ft6x36_read(&t);
        if (ret > 0) {
          g_screen_active_timer = now;
          if (!g_touch_was_down) {
            g_touch_was_down = 1;
            printf("Touch: x=%u y=%u evt=%u\r\n", t.x, t.y, t.event);
          }
          if (!g_screen_on) {
            g_screen_on = 1;
            st7789_backlight_on();
            lcd_update_status();
            g_lcd_timer = now;
          }
        } else {
          g_touch_was_down = 0;
        }
      }
      if (g_screen_on && (now - g_screen_active_timer >= SCREEN_IDLE_OFF_MS)) {
        g_screen_on = 0;
        st7789_backlight_off();
      }
    }

    /* AHT20 温湿度周期采样，结果同时供 LCD 和网页使用（独立于熄屏状态） */
    if (g_aht_ready && (now - g_aht_timer >= AHT20_POLL_MS)) {
      g_aht_timer = now;
      aht20_data_t d;
      if (aht20_read(&d) == AHT20_OK) {
        g_aht_data = d;
        g_aht_ok = 1U;
        httpd_app_update_sensor(d.temperature, d.humidity, now, 1U);
      } else {
        g_aht_ok = 0U;
        httpd_app_update_sensor(g_aht_data.temperature, g_aht_data.humidity, now, 0U);
      }
    }

    /* 屏幕状态每秒刷新（熄屏期间不刷屏，省电也省 SPI 带宽） */
    if (g_lcd_ready && g_screen_on && (now - g_lcd_timer >= 1000U)) {
      g_lcd_timer = now;
      lcd_update_status();
    }

    if (now - g_hex_send_timer >= 2000) {
      g_hex_send_timer = now;
      if (tcp_client_is_connected()) {
        /* 演示：每 2 秒发 10 字节递增的 HEX 数组，便于观察每次内容在变化 */
        uint8_t hex_data[10];
        for (int i = 0; i < 10; i++) {
          hex_data[i] = (uint8_t)(g_hex_count + i);
        }
        g_hex_count++;
        tcp_client_send_bytes(hex_data, sizeof(hex_data));
      } else {
        printf("Main: TCP Client not connected, retrying...\r\n");
        tcp_client_init();
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
