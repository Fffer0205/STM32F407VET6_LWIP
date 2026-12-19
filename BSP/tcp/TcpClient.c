/**
 * @file     TcpClient.c
 * @brief    lwIP raw API TCP 客户端实现
 * @author   fffer
 * @date     2026-08-02
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     单连接；断线后由调用方重新调用 tcp_client_init 重连
 *           lwIP 回调在 NO_SYS 模式下由主循环 MX_LWIP_Process 驱动
 */

#include "TcpClient.h"
#include "TcpCommon.h"
#include "lwip/tcp.h"
#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include <string.h>
#include <stdio.h>

/** @brief 当前连接的 PCB @note NULL 表示未初始化或已断开 */
static struct tcp_pcb *g_client_pcb = NULL;
/** @brief 连接状态标志 @note true 表示 TCP 连接已建立 */
static bool g_is_connected = false;
/** @brief 连续连接失败计数 @note 连接成功后清零 */
int g_reconnect_attempts = 0;

/** @brief 接收回调 @note 由 tcp_client_set_rx_callback 注册，可为 NULL */
static tcp_client_rx_cb_t s_rx_cb = NULL;
/** @brief 接收数据缓冲区 @note 所有回调共享，回调返回后内容可能被下一次接收覆盖 */
static uint8_t s_rx_buf[TCP_RX_BUFFER_SIZE];

static err_t tcp_client_recv_callback(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err);
static err_t tcp_client_sent_callback(void *arg, struct tcp_pcb *pcb, u16_t len);
static void tcp_client_err_callback(void *arg, err_t err);
static err_t tcp_client_connected_callback(void *arg, struct tcp_pcb *pcb, err_t err);
static err_t tcp_client_poll_callback(void *arg, struct tcp_pcb *pcb);

/** @brief 查询当前是否已连接 */
bool tcp_client_is_connected(void)
{
    return g_is_connected;
}

/**
 * @brief  lwIP 接收回调：拷贝数据、通知应用层并释放 pbuf
 * @note   数据超过 TCP_RX_BUFFER_SIZE 时截断，但 tcp_recved 仍按 p->tot_len 归还窗口
 */
static err_t tcp_client_recv_callback(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    LWIP_UNUSED_ARG(arg);

    if (p == NULL) {
        printf("TCP Client: Connection closed by server\r\n");
        tcp_close(pcb);
        g_client_pcb = NULL;
        g_is_connected = false;
        return ERR_OK;
    }

    u16_t copy_len = p->tot_len > TCP_RX_BUFFER_SIZE ? TCP_RX_BUFFER_SIZE : p->tot_len;
    pbuf_copy_partial(p, s_rx_buf, copy_len, 0);
    if (p->tot_len > TCP_RX_BUFFER_SIZE) {
        printf("TCP Client: RX too large (%u), truncated to %u\r\n", p->tot_len, TCP_RX_BUFFER_SIZE);
    }

    tcp_print_hex("TCP Client RX", s_rx_buf, copy_len);

    if (s_rx_cb != NULL) {
        s_rx_cb(s_rx_buf, copy_len);
    }

    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

/** @brief lwIP 发送完成回调 @note 当前未使用，仅占位 */
static err_t tcp_client_sent_callback(void *arg, struct tcp_pcb *pcb, u16_t len)
{
    LWIP_UNUSED_ARG(arg);
    LWIP_UNUSED_ARG(pcb);
    LWIP_UNUSED_ARG(len);
    return ERR_OK;
}

/**
 * @brief  lwIP 错误回调：连接异常断开时清理状态
 * @note   进入此回调时 lwIP 已释放 pcb，不可再对其调用 tcp_close，只需清空指针
 */
static void tcp_client_err_callback(void *arg, err_t err)
{
    LWIP_UNUSED_ARG(arg);
    printf("TCP Client: Error %d, connection lost\r\n", err);
    g_client_pcb = NULL;
    g_is_connected = false;
}

/** @brief 连接完成回调：成功则注册接收/发送/错误/轮询回调 */
static err_t tcp_client_connected_callback(void *arg, struct tcp_pcb *pcb, err_t err)
{
    LWIP_UNUSED_ARG(arg);

    if (err != ERR_OK) {
        printf("TCP Client: Connect failed, err=%d\r\n", err);
        g_client_pcb = NULL;
        g_is_connected = false;
        return err;
    }

    printf("TCP Client: Connected to server\r\n");
    g_is_connected = true;
    g_reconnect_attempts = 0;

    tcp_recv(pcb, tcp_client_recv_callback);
    tcp_sent(pcb, tcp_client_sent_callback);
    tcp_err(pcb, tcp_client_err_callback);
    tcp_poll(pcb, tcp_client_poll_callback, 4);

    return ERR_OK;
}

/** @brief lwIP 轮询回调 @note 当前未使用，仅占位 */
static err_t tcp_client_poll_callback(void *arg, struct tcp_pcb *pcb)
{
    LWIP_UNUSED_ARG(arg);
    LWIP_UNUSED_ARG(pcb);
    return ERR_OK;
}

/** @brief 创建 PCB 并异步发起连接 */
void tcp_client_init(void)
{
    if (g_client_pcb != NULL) {
        printf("TCP Client: Already initialized\r\n");
        return;
    }

    g_client_pcb = tcp_new();
    if (g_client_pcb == NULL) {
        printf("TCP Client: Failed to create PCB\r\n");
        return;
    }

    ip_addr_t server_ip;
    if (ipaddr_aton(SERVER_IP, &server_ip) != 1) {
        printf("TCP Client: Invalid server IP: %s\r\n", SERVER_IP);
        tcp_close(g_client_pcb);
        g_client_pcb = NULL;
        return;
    }

    tcp_arg(g_client_pcb, NULL);

    /* 必须在 connect 之前注册错误回调：
       否则首次连接失败时（PC 端监听未就绪 -> RST/超时），lwIP 释放 pcb 后
       静默失败，g_client_pcb 变成悬空指针，主循环重连会被
       "Already initialized" 挡住，永远无法再连接 */
    tcp_err(g_client_pcb, tcp_client_err_callback);

    err_t err = tcp_connect(g_client_pcb, &server_ip, TCP_CLIENT_PORT, tcp_client_connected_callback);
    if (err != ERR_OK) {
        printf("TCP Client: tcp_connect failed, err=%d\r\n", err);
        tcp_close(g_client_pcb);
        g_client_pcb = NULL;
        g_is_connected = false;
    }
}

/** @brief 发送任意长度的字节数组 */
void tcp_client_send_bytes(const uint8_t *data, uint16_t len)
{
    if (!g_is_connected || g_client_pcb == NULL) {
        printf("TCP Client: Not connected, cannot send\r\n");
        return;
    }

    if (len == 0) {
        return;
    }

    err_t err = tcp_write(g_client_pcb, data, len, TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("TCP Client: tcp_write failed, err=%d\r\n", err);
        return;
    }

    tcp_output(g_client_pcb);
    tcp_print_hex("TCP Client TX", data, len);
}

/** @brief 发送字符串 */
void tcp_client_send_data(char* data)
{
    tcp_client_send_bytes((const uint8_t *)data, (uint16_t)strlen(data));
}

/** @brief 注册接收回调 */
void tcp_client_set_rx_callback(tcp_client_rx_cb_t cb)
{
    s_rx_cb = cb;
}
