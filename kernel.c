/* ============================================================
 * kernel.c —— 内核主函数
 *
 * boot.S 完成底层初始化后，最后一句 `bl kmain` 跳到这里。
 * 这是第一个 C 函数，从它开始就是纯粹的 C 语言世界了。
 *
 * 本项目的 kmain 做三件事：
 *   1. 初始化串口，打印开机信息（一切调试的基础）
 *   2. 读回 vbar_el1 / spsel 两个寄存器，验证 boot.S 设置是否生效
 *   3. 主动触发一次 svc 异常，验证异常向量表工作正常
 * ============================================================ */

#include "types.h"
#include "uart.h"
#include "exc.h"

/* 把 64 位整数按 16 进制打印（裸机没有 printf，只能自己写） */
static void print_hex(uint64_t v) {
    for (int i = 60; i >= 0; i -= 4) {         /* 从最高 4 位到最低 4 位，共 16 个 nibble */
        uint64_t d = (v >> i) & 0xF;           /* 取出当前 4 位 */
        uart_putc(d < 10 ? '0' + (char)d : 'a' + (char)d - 10);  /* 转成字符输出 */
    }
}

void kmain(void) {
    uart_init();                    /* 串口是第一件要初始化的东西，之后才能打印任何信息 */
    uart_puts("\nmyos: boot ok\n"); /* 看到这行 = 启动流程全部成功 */

    /* 读回两个关键系统寄存器，打印出来人工核对：
     *   vbar_el1 —— 异常向量表基地址，应等于 exc.S 里向量表的链接地址
     *               （kernel.ld 里可以看到 .text.boot 从 0x40000000 开始，
     *                boot.S 约 0x800 字节以内，所以向量表在 0x40000800 附近）
     *   spsel    —— 栈指针选择位，1 表示 EL1 使用专属的 SP_EL1 */
    uint64_t vbar, spsel_val;
    __asm__ volatile("mrs %0, vbar_el1" : "=r"(vbar));   /* 读系统寄存器必须用内联汇编 */
    __asm__ volatile("mrs %0, spsel"    : "=r"(spsel_val));

    uart_puts("vbar_el1 = 0x"); print_hex(vbar); uart_puts("\n");
    uart_puts("spsel    = 0x"); print_hex(spsel_val); uart_puts("\n");

    /* 主动触发一次 svc（系统调用）异常，验证向量表：
     * 如果 VBAR_EL1 设置正确，CPU 会跳到 exc.S 的 sync_el1_handler，
     * 先打一个 'S'，再打印 [EXC] sync exception 和 ESR/ELR 寄存器；
     * 如果什么都没打印，说明向量表没设置对。 */
    uart_puts("triggering svc...\n");
    __asm__ volatile("svc #0");
    uart_puts("after svc\n");   /* 正常情况这行永远不会执行——
                                   handler 里死循环了，回不来 */
    while (1) ;                 /* 内核没有"退出"的概念，只能原地循环 */
}
