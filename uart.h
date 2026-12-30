#ifndef UART_H
#define UART_H

/* 串口驱动对外接口（实现在 uart.c）。
 * 裸机世界的"printf"全靠这四个函数。 */

void uart_init(void);         /* 初始化串口：波特率 115200、8N1、开 FIFO、使能收发 */
void uart_putc(char c);       /* 发送一个字符（FIFO 满时阻塞等待） */
char uart_getc(void);         /* 接收一个字符（FIFO 空时阻塞等待） */
void uart_puts(const char* s);/* 发送一个以 \0 结尾的字符串（\n 自动补 \r） */

#endif
