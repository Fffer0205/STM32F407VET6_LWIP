/**
 * @file     TcpServer.h
 * @brief    lwIP raw API TCP 服务器（多客户端槽位管理，支持回显与广播）
 * @author   fffer
 * @date     2026-08-02
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     工程为 NO_SYS 模式，lwIP 回调在主循环 MX_LWIP_Process 中被调用；
 *           每个客户端按接入顺序占用一个槽位（0 ~ MAX_TCP_CLIENTS-1），
 *           接收缓冲区为模块内静态缓冲区，回调收到的 data 指针仅在回调执行期间有效
 */

#ifndef _TCPSERVER_H_
#define _TCPSERVER_H_

#include <stdint.h>
#include "lwip/tcp.h"

/** @brief 服务器监听端口 @note 合法范围 1~65535，绑定到任意本地地址 */
#define TCP_SERVER_PORT        8888

/** @brief 最大同时在线客户端数 @note 超出后新连接会被 tcp_abort 拒绝 */
#define MAX_TCP_CLIENTS        10

/** @brief 单次接收缓冲大小 @note 单位字节，超过此长度的数据包会被截断 */
#define TCP_BUFFER_SIZE        1024

/**
 * @brief TCP Server 接收回调函数类型
 * @param slot  来自哪个客户端槽位 (0 ~ MAX_TCP_CLIENTS-1)
 * @param data  收到的原始字节（不含 \0 结尾，可能含 0x00）
 * @param len   字节长度，最大 TCP_BUFFER_SIZE
 */
typedef void (*tcp_server_rx_cb_t)(int slot, const uint8_t *data, uint16_t len);

/**
 * @brief  创建监听 PCB 并开始接受客户端连接
 * @note   绑定到任意本地地址的 TCP_SERVER_PORT 端口；已初始化时直接返回
 */
void tcp_server_init(void);

/**
 * @brief  注册接收回调
 * @param  cb  回调函数，传 NULL 取消回调
 * @note   收到的原始字节会以 (slot, data, len) 形式交给回调处理
 */
void tcp_server_set_rx_callback(tcp_server_rx_cb_t cb);

/**
 * @brief  向指定槽位的客户端发送字节
 * @param  slot  客户端槽位，合法范围 0 ~ MAX_TCP_CLIENTS-1
 * @param  data  待发送数据，len 非 0 时不可为 NULL
 * @param  len   字节长度，为 0 时直接返回 0 不发送
 * @return 0 成功；-1 失败（槽位非法、客户端未连接或 tcp_write 失败）
 */
int tcp_server_send_to_client(int slot, const uint8_t *data, uint16_t len);

/**
 * @brief  向所有已连接客户端广播字节
 * @param  data  待发送数据，len 非 0 时不可为 NULL
 * @param  len   字节长度
 * @note   发送失败的槽位被跳过，不影响其它客户端
 */
void tcp_server_broadcast(const uint8_t *data, uint16_t len);

#endif
