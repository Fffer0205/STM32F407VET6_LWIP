/**
 * @file     TcpClient.h
 * @brief    lwIP raw API TCP 客户端（单连接，支持断线后由调用方重连）
 * @author   fffer
 * @date     2026-08-02
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     工程为 NO_SYS 模式，lwIP 回调在主循环 MX_LWIP_Process 中被调用，
 *           回调内不要做阻塞操作；接收缓冲区为模块内静态缓冲区，
 *           回调收到的 data 指针仅在回调执行期间有效，需要保留请自行拷贝
 */

#ifndef _TCPCLIENT_H_
#define _TCPCLIENT_H_

#include <stdbool.h>
#include <stdint.h>
#include "lwip/tcp.h"

/** @brief 目标服务器 IP 字符串 @note 点分十进制格式，由 ipaddr_aton 解析 */
#define SERVER_IP "192.168.1.100"

/** @brief 目标服务器端口 @note 合法范围 1~65535 */
#define TCP_CLIENT_PORT 1030

/** @brief 最大重连尝试次数 @note 连接成功后 g_reconnect_attempts 清零 */
#define MAX_RECONNECT_ATTEMPTS 5

/** @brief 单次接收缓冲大小 @note 单位字节，超过此长度的数据包会被截断 */
#define TCP_RX_BUFFER_SIZE 1024

/** @brief 连续连接失败计数 @note 连接成功后清零，供调用方判断重连策略 */
extern int g_reconnect_attempts;

/**
 * @brief TCP Client 接收回调函数类型
 * @param data  收到的原始字节（不含 \0 结尾，可能含 0x00）
 * @param len   字节长度，最大 TCP_RX_BUFFER_SIZE
 */
typedef void (*tcp_client_rx_cb_t)(const uint8_t *data, uint16_t len);

/**
 * @brief  创建 PCB 并异步发起连接
 * @note   非阻塞：连接结果在 tcp_client_connected_callback 中体现，
 *         期间可用 tcp_client_is_connected 查询状态；已初始化时直接返回
 */
void tcp_client_init(void);

/**
 * @brief  查询当前是否已连接
 * @return true 已连接；false 未连接或连接已断开
 */
bool tcp_client_is_connected(void);

/**
 * @brief  发送字符串（内部按 strlen 定长）
 * @param  data  NUL 结尾的字符串，不可为 NULL
 * @warning 未连接时直接返回并打印提示，不发送
 */
void tcp_client_send_data(char* data);

/**
 * @brief  发送任意长度的字节数组
 * @param  data  待发送数据，len 非 0 时不可为 NULL
 * @param  len   字节长度，为 0 时直接返回
 * @warning 未连接时直接返回并打印提示，不发送
 */
void tcp_client_send_bytes(const uint8_t *data, uint16_t len);

/**
 * @brief  注册接收回调
 * @param  cb  回调函数，传 NULL 取消回调
 * @note   收到的原始字节会以 (data, len) 形式交给回调处理
 */
void tcp_client_set_rx_callback(tcp_client_rx_cb_t cb);

#endif
