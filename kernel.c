/* ============================================================
 * kernel.c —— 内核主函数
 *
 * boot.S 完成底层初始化后，最后一句 `bl kmain` 跳到这里。
 * 这是第一个 C 函数，从它开始就是纯粹的 C 语言世界了。
 *
 * 本项目的 kmain 做四件事：
 *   1. 初始化串口，打印开机信息（一切调试的基础）
 *   2. BSS 实验：打印未初始化全局数组，验证 boot.S 清零循环生效
 *   3. 读回 vbar_el1 / spsel 两个寄存器，验证 boot.S 设置是否生效
 *   4. echo 回显：等键盘输入并原样打回（第一次实现输入→输出闭环）
 *
 * svc 异常实验代码保留在下方，用 #if 0 禁用——echo 是死循环，
 * svc 放它后面永远执行不到；想跑异常实验把 #if 0 改成 #if 1，
 * 并同时注释掉下面的 echo 循环。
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

/* BSS 实验：故意不初始化的全局数组。
 * C 规定它必须自动为 0，由 boot.S 的清零循环负责。
 * 10 个 × 8 字节 = 80 字节 = 0xa 个 8 字节清零轮次（__bss_size）。
 * volatile 防止编译器"知道它是 0"而把读取折叠成常量——
 * 加了它，打印的值是真从内存里读出来的，实验才诚实。 */
static volatile uint64_t bss_buf[10];

void kmain(void) {
    uart_init();                    /* 串口是第一件要初始化的东西，之后才能打印任何信息 */
    uart_puts("\nmyos: boot ok\n"); /* 看到这行 = 启动流程全部成功 */

    /* BSS 实验：打印未初始化数组的元素。
     * 如果 boot.S 清零循环工作正常，这里必然是 0；
     * 如果注释掉 boot.S 的清零循环（真实硬件上），这里就是内存垃圾。 */
    uart_puts("bss_buf[3] = 0x"); print_hex(bss_buf[3]); uart_puts("\n");
    uart_puts("bss_buf[9] = 0x"); print_hex(bss_buf[9]); uart_puts("\n");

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

    /* ---- svc 异常实验（已禁用；想重跑把 0 改成 1，并注释掉下面的 echo 循环）----
     * 主动执行 svc #0 触发同步异常，验证异常向量表：
     * CPU 会跳到 exc.S 的 sync_el1_handler，先打一个 'S'，
     * 再打印 [EXC] 和 ESR/ELR 寄存器（原理见 README §32–§35）。
     * 注意：echo 是死循环，这段放在它后面永远执行不到。 */
#if 0
    uart_puts("triggering svc...\n");
    __asm__ volatile("svc #0");
    uart_puts("after svc\n");   /* 正常情况这行永远不会执行——handler 死循环了 */
#endif

    /* ---- 异常深化实验：三种异常全部"处理并返回" ----
     * exc.S 现在保存/恢复全部寄存器（x0~x30 + elr/spsr），
     * exc.c 按 EC 字段分类处理，必要时 elr+4 跳过出错指令，
     * 最后 eret 回到这里继续执行——这就是"系统调用能返回"的本质。 */
    uart_puts("\n--- exception experiments ---\n");

    uart_puts("\n[1] svc #0x1234");
    __asm__ volatile("svc #0x1234");       /* 系统调用异常：imm16=0x1234 进 ESR 的 ISS 字段 */
    uart_puts("[1] returned\n");           /* 能打印 = eret 返回成功 */

    uart_puts("\n[2] undefined instruction");
    __asm__ volatile(".word 0x00000000");  /* 0x00000000 = UDF #0，一条非法指令 */
    uart_puts("[2] returned\n");

    uart_puts("\n[3] data abort: read 0x100000000");
    {
        volatile uint64_t bad = *(volatile uint64_t*)0x100000000ULL;  /* 4GB 处：QEMU virt 未映射区域 */
        (void)bad;
    }
    uart_puts("[3] returned\n");

    uart_puts("\n--- all exceptions returned ---\n");

    /* ---- echo 回显循环 ----
     * uart_getc 阻塞等键盘：QEMU -nographic 下你在终端敲的键
     * 会从串口 RX 线进来（FIFO 收到字节，RXFE 变 0）。
     * 读到什么就打回什么——第一次实现"输入→处理→输出"闭环。
     * 回车键：终端实际发送的是 \r，回显成 \r\n 才会正常换行。 */
    uart_puts("\necho> ");
    while (1) {
        char c = uart_getc();
        if (c == '\r') {
            /* 回车：精确发 CR+LF 两个字符。
             * 不用 uart_puts("\r\n")——它会给每个 \n 自动补 \r，
             * 实际发出 \r \r \n 三个字符。 */
            uart_putc('\r');
            uart_putc('\n');
            uart_puts("echo> ");   /* 每次回车后重新打提示符（REPL 风格） */
        } else {
            /* 收到什么打回什么 = 回显（echo）。
             * 屏幕上的字符是内核打回来的，不是终端显示的按键：
             * QEMU 把终端切成 raw 模式，终端不再自己显示输入。
             * 想自证：把下面改成 uart_putc('#')，敲 hello 屏幕只会出 ##### */
            uart_putc(c);
        }
    }
}
