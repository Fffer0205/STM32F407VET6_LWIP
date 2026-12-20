/**
 * @file     HttpdApp.c
 * @brief    lwIP httpd 应用层：启动 HTTP 服务并注册 CGI / SSI 接口
 * @author   fffer
 * @date     2026-11-21
 * @version  V1.1
 * @email    2719406056@qq.com
 * @note     网页：/index.shtml（源文件 BSP/web/fs/index.shtml，由 tools/gen_fsdata.bat
 *           生成 LWIP/App/fsdata_custom.c）
 *           数据接口：/data.shtml（纯文本 "温度|湿度|数据年龄秒数"，供网页 JS 轮询）
 *
 *           CGI 控制接口（GET）：
 *             /led?state=1        点亮 LED（LED_GPIO_Port / LED_Pin，PB2）
 *             /led?state=0        熄灭 LED（PB2）
 *             /led?state=toggle   翻转 LED（PB2）
 *             /led?state=on/off   与 1/0 等价
 *           处理完成后跳回 /index.shtml。
 *
 *           SSI 接口：
 *             <!--#led-->   被替换成 ON/OFF 状态标记
 *             <!--#temp-->  温度（℃），无效时为 --.-
 *             <!--#humi-->  湿度（%RH），无效时为 --.-
 *             <!--#age-->   距上次成功测量的秒数，无效时为 -
 *
 *           注意：CGI 只支持 GET 方式，参数必须写在 URL 里。
 */

#include "HttpdApp.h"
#include "lwip/apps/httpd.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

/** @brief 温湿度数据副本 @note 由 httpd_app_update_sensor 更新，SSI 回调只读 */
static float s_temperature = 0.0f;
static float s_humidity = 0.0f;
static uint32_t s_sensor_tick = 0;
static uint8_t s_sensor_valid = 0;

/**
 * @brief  在 URL 参数中查找指定名字的值
 * @param  num_params  参数个数
 * @param  param       参数名数组
 * @param  value       参数值数组
 * @param  name        要查找的参数名
 * @return 参数值字符串；找不到返回 NULL
 */
static const char *cgi_get_param(int num_params, char *param[], char *value[], const char *name)
{
    for (int i = 0; i < num_params; i++) {
        if (strcmp(param[i], name) == 0) {
            return value[i];
        }
    }
    return NULL;
}

/**
 * @brief  /led CGI 处理函数：按 state 参数控制 LED
 * @param  iIndex      CGI 表下标（未使用）
 * @param  iNumParams  参数个数
 * @param  pcParam     参数名数组
 * @param  pcValue     参数值数组
 * @return 跳转目标 URI，固定为 "/index.shtml"
 * @note   state 缺省或取值不在 {1,0,toggle,on,off} 内时不改变 LED 状态
 */
static const char *led_cgi_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[])
{
    (void)iIndex;

    const char *state = cgi_get_param(iNumParams, pcParam, pcValue, "state");
    printf("HTTP CGI: /led state=%s\r\n", (state != NULL) ? state : "(none)");
    if (state != NULL) {
        if (strcmp(state, "1") == 0 || strcmp(state, "on") == 0) {
            HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
        } else if (strcmp(state, "0") == 0 || strcmp(state, "off") == 0) {
            HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
        } else if (strcmp(state, "toggle") == 0) {
            HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
        }
    }

    /* 处理完回到首页；返回的字符串必须是文件系统里存在的 URI */
    return "/index.shtml";
}

/**
 * @brief  把浮点数格式化为 1 位小数（不依赖 printf 的浮点支持）
 * @param  buf  输出缓冲区，至少 10 字节
 * @param  v    待格式化数值
 * @note   输出如 "-12.3"，四舍五入到 0.1
 */
static void format_tenths(char *buf, float v)
{
    int32_t x = (int32_t)(v * 10.0f + ((v >= 0.0f) ? 0.5f : -0.5f));
    if (x < 0) {
        snprintf(buf, 10, "-%ld.%ld", (long)(-x / 10), (long)(-x % 10));
    } else {
        snprintf(buf, 10, "%ld.%ld", (long)(x / 10), (long)(x % 10));
    }
}

/**
 * @brief  SSI 处理函数：按标签下标填充页面内容
 * @param  iIndex      SSI 标签下标（对应 s_ssi_tags）
 * @param  pcInsert    输出缓冲区
 * @param  iInsertLen  输出缓冲区可用长度
 * @return 实际写入的字节数（不超过 iInsertLen）
 */
static u16_t ssi_handler(int iIndex, char *pcInsert, int iInsertLen)
{
    char tmp[40];
    const char *out = "";

    switch (iIndex) {
    case 0: { /* led */
        const char *state = (HAL_GPIO_ReadPin(LED_GPIO_Port, LED_Pin) == GPIO_PIN_SET)
                          ? "<span class=\"on\">ON</span>"
                          : "<span class=\"off\">OFF</span>";
        out = state;
        break;
    }
    case 1: /* temp */
        if (s_sensor_valid) {
            format_tenths(tmp, s_temperature);
            out = tmp;
        } else {
            out = "--.-";
        }
        break;
    case 2: /* humi */
        if (s_sensor_valid) {
            format_tenths(tmp, s_humidity);
            out = tmp;
        } else {
            out = "--.-";
        }
        break;
    case 3: /* age */
        if (s_sensor_valid) {
            uint32_t age = (HAL_GetTick() - s_sensor_tick) / 1000U;
            snprintf(tmp, sizeof(tmp), "%lu", (unsigned long)age);
            out = tmp;
        } else {
            out = "-";
        }
        break;
    default:
        break;
    }

    size_t len = strlen(out);
    if (len > (size_t)iInsertLen) {
        len = (size_t)iInsertLen;
    }
    memcpy(pcInsert, out, len);
    return (u16_t)len;
}

/** @brief CGI 路由表 */
static const tCGI s_cgis[] = {
    { "/led", led_cgi_handler },
};

/** @brief SSI 标签表 @note 顺序必须与 ssi_handler 的 case 对应 */
static const char *s_ssi_tags[] = {
    "led",
    "temp",
    "humi",
    "age",
};

/** @brief 初始化 lwIP HTTP 服务器并注册 CGI / SSI 接口 */
void httpd_app_init(void)
{
    /* 监听 HTTPD_SERVER_PORT（默认 80） */
    httpd_init();

    /* 注册 CGI，按钮请求 /led?... 时会调用 led_cgi_handler */
    http_set_cgi_handlers(s_cgis, (int)(sizeof(s_cgis) / sizeof(s_cgis[0])));

    /* 注册 SSI，页面中的 <!--#led--> 等由 ssi_handler 填充 */
    http_set_ssi_handler(ssi_handler, s_ssi_tags, (int)(sizeof(s_ssi_tags) / sizeof(s_ssi_tags[0])));

    printf("HTTP Server: Listening on port %d, page /index.shtml\r\n", HTTPD_SERVER_PORT);
}

/** @brief 更新网页显示的温湿度数据 */
void httpd_app_update_sensor(float temperature, float humidity, uint32_t update_tick, uint8_t valid)
{
    s_temperature = temperature;
    s_humidity = humidity;
    s_sensor_valid = valid ? 1U : 0U;
    if (valid) {
        s_sensor_tick = update_tick;
    }
}
