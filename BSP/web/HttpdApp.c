/**
  ******************************************************************************
  * @file    HttpdApp.c
  * @brief   lwIP httpd 应用层：启动 HTTP 服务并注册 CGI / SSI 接口
  *
  * 网页：/index.shtml（源文件 BSP/web/fs/index.shtml，由 makefsdata 生成
  *       LWIP/App/fsdata_custom.c）
  *
  * CGI 控制接口（GET）：
  *   /led?state=1        点亮 LED（PB2）
  *   /led?state=0        熄灭 LED（PB2）
  *   /led?state=toggle   翻转 LED（PB2）
  *   /led?state=on/off   与 1/0 等价
  * 处理完成后跳回 /index.shtml。
  *
  * SSI 接口：
  *   <!--#led--> 被替换成 ON/OFF 状态标记。
  *
  * 注意：CGI 只支持 GET 方式，参数必须写在 URL 里。
  ******************************************************************************
  */

#include "HttpdApp.h"
#include "lwip/apps/httpd.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

/* 在 URL 参数中查找指定名字的值，找不到返回 NULL */
static const char *cgi_get_param(int num_params, char *param[], char *value[], const char *name)
{
    for (int i = 0; i < num_params; i++) {
        if (strcmp(param[i], name) == 0) {
            return value[i];
        }
    }
    return NULL;
}

/* /led?state=1|0|toggle|on|off */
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

/* SSI：把 <!--#led--> 替换成当前引脚状态 */
static u16_t led_ssi_handler(int iIndex, char *pcInsert, int iInsertLen)
{
    (void)iIndex;

    const char *state = (HAL_GPIO_ReadPin(LED_GPIO_Port, LED_Pin) == GPIO_PIN_SET)
                      ? "<span class=\"on\">ON</span>"
                      : "<span class=\"off\">OFF</span>";

    size_t len = strlen(state);
    if (len > (size_t)iInsertLen) {
        len = (size_t)iInsertLen;
    }
    memcpy(pcInsert, state, len);
    return (u16_t)len;
}

static const tCGI s_cgis[] = {
    { "/led", led_cgi_handler },
};

static const char *s_ssi_tags[] = {
    "led",
};

void httpd_app_init(void)
{
    /* 监听 HTTPD_SERVER_PORT（默认 80） */
    httpd_init();

    /* 注册 CGI，按钮请求 /led?... 时会调用 led_cgi_handler */
    http_set_cgi_handlers(s_cgis, (int)(sizeof(s_cgis) / sizeof(s_cgis[0])));

    /* 注册 SSI，页面中的 <!--#led--> 由 led_ssi_handler 填充 */
    http_set_ssi_handler(led_ssi_handler, s_ssi_tags, (int)(sizeof(s_ssi_tags) / sizeof(s_ssi_tags[0])));

    printf("HTTP Server: Listening on port %d, page /index.shtml\r\n", HTTPD_SERVER_PORT);
}
