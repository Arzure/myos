/* ============================================================
 * uart.c —— 串口驱动（内核的"显示器"）
 *
 * QEMU 的 virt 虚拟机在物理地址 0x09000000 放了一颗 ARM PL011 串口。
 * 内核往它写一个字节，QEMU 就把这个字节显示到终端上。
 * 裸机没有任何屏幕可用，串口是唯一的输出/调试手段。
 *
 * 工作原理（MMIO，内存映射 IO）：
 *   硬件寄存器被映射成普通内存地址，直接读写这些"内存"
 *   就是在操作硬件。必须加 volatile，防止编译器把
 *   "看起来没意义"的读写优化掉。
 * ============================================================ */

#include "types.h"
#include "uart.h"

#define UART0_BASE 0x09000000UL   /* PL011 串口在 QEMU virt 机器上的固定地址 */

/* PL011 的各寄存器 = 基地址 + 偏移量（偏移由 PL011 芯片手册定义） */
#define UART_DR    (UART0_BASE + 0x00UL)  /* 数据寄存器：写入 = 发送一个字节 */
#define UART_FR    (UART0_BASE + 0x18UL)  /* 标志寄存器：bit5 TXFF=1 表示发送 FIFO 已满 */
#define UART_IBRD  (UART0_BASE + 0x24UL)  /* 波特率分频值的整数部分 */
#define UART_FBRD  (UART0_BASE + 0x28UL)  /* 波特率分频值的小数部分 */
#define UART_LCRH  (UART0_BASE + 0x2CUL)  /* 线路控制：数据位/停止位/FIFO 开关 */
#define UART_CR    (UART0_BASE + 0x30UL)  /* 控制寄存器：总开关和收发使能 */

static inline void mmio_write(uint64_t addr, uint32_t val) {
    *(volatile uint32_t*)addr = val;   /* volatile：每次都真的写硬件，不许优化 */
}

static inline uint32_t mmio_read(uint64_t addr) {
    return *(volatile uint32_t*)addr;
}

void uart_init(void) {
    /* QEMU PL011：24MHz 时钟，115200 波特率
     * 波特率分频 = 24000000 / (16 * 115200) = 13.0208...
     * 整数部分 13 写进 IBRD，小数部分 0.0208*64≈1 写进 FBRD */
    mmio_write(UART_IBRD, 13);
    mmio_write(UART_FBRD, 1);
    mmio_write(UART_LCRH, 0x70);   /* 8 数据位、无校验、1 停止位（8N1）+ 开启 FIFO */
    mmio_write(UART_CR,   0x301);  /* bit0 UARTEN 使能串口 | bit8 TXE 发送 | bit9 RXE 接收 */
}

void uart_putc(char c) {
    while (mmio_read(UART_FR) & (1UL << 5))   /* bit5 = TXFF：FIFO 满就一直等 */
        ;
    mmio_write(UART_DR, (uint32_t)c);          /* FIFO 有空位了，把字节写进数据寄存器 */
}

char uart_getc(void) {
    while (mmio_read(UART_FR) & (1UL << 4))   /* bit4 = RXFE：接收 FIFO 空（Empty）就一直等。
                                               * 与 TXFF 对称：TXFF=1 不能写，RXFE=1 不能读 */
        ;
    return (char)(mmio_read(UART_DR) & 0xFF); /* 读数据寄存器。DR 是 32 位：低 8 位是数据，
                                               * bit11~8 是错误标志（溢出/校验错等），必须掩掉 */
}

void uart_puts(const char* s) {
    while (*s) {
        if (*s == '\n') uart_putc('\r');  /* 终端约定换行必须输出 \r\n 两个字符 */
        uart_putc(*s++);
    }
}
