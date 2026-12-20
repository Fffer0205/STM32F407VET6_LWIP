/**
 * @file     HttpdApp.h
 * @brief    lwIP HTTP 服务器应用入口（CGI / SSI 控制接口）
 * @author   fffer
 * @date     2026-11-21
 * @version  V1.1
 * @email    2719406056@qq.com
 */

#ifndef _HTTPD_APP_H_
#define _HTTPD_APP_H_

#include <stdint.h>

/**
 * @brief  初始化 lwIP HTTP 服务器（HTTPD_SERVER_PORT）并注册 CGI / SSI 接口
 * @note   需要在 MX_LWIP_Init() 之后调用
 *         CGI：/led?state=1|0|toggle|on|off
 *         SSI：<!--#led-->  <!--#temp-->  <!--#humi-->  <!--#age-->
 */
void httpd_app_init(void);

/**
 * @brief  更新网页显示的温湿度数据（由主循环测量 AHT20 后调用）
 * @param  temperature  温度，单位 ℃
 * @param  humidity     相对湿度，单位 %RH
 * @param  update_tick  本次成功测量的 HAL_GetTick() 时间戳
 * @param  valid        1 数据有效 / 0 读取失败（网页显示 --.-）
 * @note   网页 SSI 与 /data.shtml 读取这里保存的副本，不直接访问传感器
 */
void httpd_app_update_sensor(float temperature, float humidity, uint32_t update_tick, uint8_t valid);

#endif /* _HTTPD_APP_H_ */
