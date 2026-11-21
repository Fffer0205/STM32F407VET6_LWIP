#ifndef _HTTPD_APP_H_
#define _HTTPD_APP_H_

/**
  * @brief 初始化 lwIP HTTP 服务器（端口 80）并注册控制接口
  * @note  需要在 MX_LWIP_Init() 之后调用
  */
void httpd_app_init(void);

#endif /* _HTTPD_APP_H_ */
