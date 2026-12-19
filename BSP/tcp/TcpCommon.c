/**
 * @file     TcpCommon.c
 * @brief    TCP 调试辅助：十六进制数据打印实现
 * @author   fffer
 * @date     2026-08-09
 * @version  V1.0
 * @email    2719406056@qq.com
 */

#include "TcpCommon.h"
#include <stdio.h>

/** @brief 将一段字节按 16 进制打印到串口 */
void tcp_print_hex(const char *tag, const uint8_t *data, uint16_t len)
{
    printf("%s [%u]\r\n  ", tag, len);
    for (uint16_t i = 0; i < len; i++) {
        printf("%02X ", data[i]);
        if ((i & 0x0F) == 0x0F) {
            printf("\r\n  ");
        }
    }
    printf("\r\n");
}
