/**
 * @file     TcpServer.c
 * @brief    lwIP raw API TCP 服务器实现
 * @author   fffer
 * @date     2026-08-02
 * @version  V1.0
 * @email    2719406056@qq.com
 * @note     每个客户端通过 tcp_arg 保存槽位号，回调中据此找回槽位
 *           收到数据后先交给应用回调，再原样回显
 */

#include "TcpServer.h"
#include "TcpCommon.h"
#include "lwip/tcp.h"
#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include <string.h>
#include <stdio.h>

/** @brief 监听 PCB @note NULL 表示未初始化 */
static struct tcp_pcb *g_server_pcb = NULL;
/** @brief 客户端 PCB 槽位表 @note 下标即槽位号，NULL 表示该槽位空闲 */
static struct tcp_pcb *g_client_pcbs[MAX_TCP_CLIENTS] = {NULL};

/** @brief 接收回调 @note 由 tcp_server_set_rx_callback 注册，可为 NULL */
static tcp_server_rx_cb_t s_rx_cb = NULL;
/** @brief 接收数据缓冲区 @note 所有客户端共享，回调返回后内容可能被下一次接收覆盖 */
static uint8_t s_rx_buf[TCP_BUFFER_SIZE];

static err_t tcp_server_accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err);
static err_t tcp_server_recv_callback(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err);
static err_t tcp_server_sent_callback(void *arg, struct tcp_pcb *pcb, u16_t len);
static void tcp_server_err_callback(void *arg, err_t err);
static err_t tcp_server_poll_callback(void *arg, struct tcp_pcb *pcb);

/** @brief 查找空闲客户端槽位 @return 槽位号 0 ~ MAX_TCP_CLIENTS-1；-1 表示已满 */
static int find_free_client_slot(void)
{
    for (int i = 0; i < MAX_TCP_CLIENTS; i++) {
        if (g_client_pcbs[i] == NULL) {
            return i;
        }
    }
    return -1;
}

/** @brief 按 PCB 查找并清空对应槽位 @param pcb 已断开客户端的 PCB */
static void remove_client(struct tcp_pcb *pcb)
{
    for (int i = 0; i < MAX_TCP_CLIENTS; i++) {
        if (g_client_pcbs[i] == pcb) {
            g_client_pcbs[i] = NULL;
            printf("TCP Server: Client %d removed\r\n", i);
            break;
        }
    }
}

/** @brief 接受新连接：分配槽位并注册各回调，槽位已满时拒绝连接 */
static err_t tcp_server_accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    LWIP_UNUSED_ARG(arg);

    if (err != ERR_OK) {
        printf("TCP Server: Accept error %d\r\n", err);
        return err;
    }

    int slot = find_free_client_slot();
    if (slot < 0) {
        printf("TCP Server: Max clients reached, rejecting\r\n");
        tcp_abort(newpcb);
        return ERR_MEM;
    }

    g_client_pcbs[slot] = newpcb;

    tcp_arg(newpcb, (void *)(uintptr_t)slot);
    tcp_recv(newpcb, tcp_server_recv_callback);
    tcp_sent(newpcb, tcp_server_sent_callback);
    tcp_err(newpcb, tcp_server_err_callback);
    tcp_poll(newpcb, tcp_server_poll_callback, 4);

    printf("TCP Server: New client [%d] connected\r\n", slot);
    return ERR_OK;
}

/**
 * @brief  lwIP 接收回调：拷贝数据、通知应用层、回显并释放 pbuf
 * @note   数据超过 TCP_BUFFER_SIZE 时截断，但 tcp_recved 仍按 p->tot_len 归还窗口
 */
static err_t tcp_server_recv_callback(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    int slot = (int)(uintptr_t)arg;

    if (p == NULL) {
        printf("TCP Server: Client [%d] disconnected\r\n", slot);
        remove_client(pcb);
        tcp_close(pcb);
        return ERR_OK;
    }

    u16_t copy_len = p->tot_len > TCP_BUFFER_SIZE ? TCP_BUFFER_SIZE : p->tot_len;
    pbuf_copy_partial(p, s_rx_buf, copy_len, 0);
    if (p->tot_len > TCP_BUFFER_SIZE) {
        printf("TCP Server: RX too large (%u), truncated to %u\r\n", p->tot_len, TCP_BUFFER_SIZE);
    }

    tcp_print_hex("TCP Server RX", s_rx_buf, copy_len);

    if (s_rx_cb != NULL) {
        s_rx_cb(slot, s_rx_buf, copy_len);
    }

    /* 原样回显原始字节（不再按字符串处理） */
    tcp_write(pcb, s_rx_buf, copy_len, TCP_WRITE_FLAG_COPY);

    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);

    tcp_output(pcb);
    return ERR_OK;
}

/** @brief lwIP 发送完成回调 @note 当前未使用，仅占位 */
static err_t tcp_server_sent_callback(void *arg, struct tcp_pcb *pcb, u16_t len)
{
    LWIP_UNUSED_ARG(arg);
    LWIP_UNUSED_ARG(pcb);
    LWIP_UNUSED_ARG(len);
    return ERR_OK;
}

/**
 * @brief  lwIP 错误回调：按槽位清理已异常断开的客户端
 * @note   进入此回调时 lwIP 已释放 pcb，不可再对其调用 tcp_close
 */
static void tcp_server_err_callback(void *arg, err_t err)
{
    int slot = (int)(uintptr_t)arg;
    printf("TCP Server: Client [%d] error %d\r\n", slot, err);
    if (slot >= 0 && slot < MAX_TCP_CLIENTS && g_client_pcbs[slot] != NULL) {
        remove_client(g_client_pcbs[slot]);
    }
}

/** @brief lwIP 轮询回调 @note 当前未使用，仅占位 */
static err_t tcp_server_poll_callback(void *arg, struct tcp_pcb *pcb)
{
    LWIP_UNUSED_ARG(arg);
    LWIP_UNUSED_ARG(pcb);
    return ERR_OK;
}

/** @brief 创建监听 PCB 并开始接受客户端连接 */
void tcp_server_init(void)
{
    if (g_server_pcb != NULL) {
        printf("TCP Server: Already initialized\r\n");
        return;
    }

    g_server_pcb = tcp_new();
    if (g_server_pcb == NULL) {
        printf("TCP Server: Failed to create PCB\r\n");
        return;
    }

    ip_addr_t any_addr;
    ip_addr_set_any(false, &any_addr);

    err_t err = tcp_bind(g_server_pcb, &any_addr, TCP_SERVER_PORT);
    if (err != ERR_OK) {
        printf("TCP Server: tcp_bind failed, err=%d\r\n", err);
        tcp_close(g_server_pcb);
        g_server_pcb = NULL;
        return;
    }

    g_server_pcb = tcp_listen(g_server_pcb);
    if (g_server_pcb == NULL) {
        printf("TCP Server: tcp_listen failed\r\n");
        return;
    }

    tcp_accept(g_server_pcb, tcp_server_accept_callback);

    printf("TCP Server: Listening on port %d\r\n", TCP_SERVER_PORT);
}

/** @brief 注册接收回调 */
void tcp_server_set_rx_callback(tcp_server_rx_cb_t cb)
{
    s_rx_cb = cb;
}

/** @brief 向指定槽位的客户端发送字节 */
int tcp_server_send_to_client(int slot, const uint8_t *data, uint16_t len)
{
    if (slot < 0 || slot >= MAX_TCP_CLIENTS) {
        printf("TCP Server: Invalid slot %d\r\n", slot);
        return -1;
    }

    struct tcp_pcb *pcb = g_client_pcbs[slot];
    if (pcb == NULL) {
        printf("TCP Server: Client [%d] not connected\r\n", slot);
        return -1;
    }

    if (len == 0) {
        return 0;
    }

    err_t err = tcp_write(pcb, data, len, TCP_WRITE_FLAG_COPY);
    if (err != ERR_OK) {
        printf("TCP Server: tcp_write to client [%d] failed, err=%d\r\n", slot, err);
        return -1;
    }

    tcp_output(pcb);
    return 0;
}

/** @brief 向所有已连接客户端广播字节 */
void tcp_server_broadcast(const uint8_t *data, uint16_t len)
{
    for (int i = 0; i < MAX_TCP_CLIENTS; i++) {
        if (g_client_pcbs[i] != NULL) {
            tcp_server_send_to_client(i, data, len);
        }
    }
}
