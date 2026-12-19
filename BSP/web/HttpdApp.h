/**
 * @file     HttpdApp.h
 * @brief    lwIP HTTP 服务器应用入口（CGI / SSI 控制接口）
 * @author   fffer
 * @date     2026-11-21
 * @version  V1.0
 * @email    2719406056@qq.com
 */

#ifndef _HTTPD_APP_H_
#define _HTTPD_APP_H_

/**
 * @brief  初始化 lwIP HTTP 服务器（HTTPD_SERVER_PORT）并注册 CGI / SSI 接口
 * @note   需要在 MX_LWIP_Init() 之后调用
 *         CGI：/led?state=1|0|toggle|on|off；SSI：<!--#led-->
 */
void httpd_app_init(void);

#endif /* _HTTPD_APP_H_ */
