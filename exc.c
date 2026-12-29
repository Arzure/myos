/* ============================================================
 * exc.c —— 异常处理的 C 部分
 *
 * exc.S 的汇编 handler 只负责最快地把关键寄存器读出来，
 * 格式化打印这种"慢活"交给这里的 C 函数。
 *
 * 两个参数来自汇编代码读出的系统寄存器：
 *   esr (ESR_EL1)：异常原因。例如 0x56000000 表示
 *                  "AArch64 状态下执行了 svc 指令"。
 *                  高 6 位（bit31~26）是异常类别 EC 字段：
 *                  0x15 = SVC，0x24 = 数据访问（缺页/总线错误）等。
 *   elr (ELR_EL1)：异常返回地址。即触发异常的指令附近的地址，
 *                  用来定位"异常发生在代码的哪一行"。
 * ============================================================ */

#include "types.h"
#include "exc.h"
#include "uart.h"

/* 打印 16 进制，带 0x 前缀（和 kernel.c 里的版本略有不同） */
static void print_hex(uint64_t v) {
    uart_puts("0x");
    for (int i = 60; i >= 0; i -= 4) {         /* 从最高 4 位到最低 4 位，共 16 个 nibble */
        uint64_t d = (v >> i) & 0xF;           /* 取出当前 4 位 */
        uart_putc(d < 10 ? '0' + (char)d : 'a' + (char)d - 10);  /* 转成字符输出 */
    }
}

void exc_sync_handler(uint64_t esr, uint64_t elr) {
    uart_puts("\n[EXC] sync exception\n");
    uart_puts("  ESR_EL1 = "); print_hex(esr); uart_puts("\n");
    uart_puts("  ELR_EL1 = "); print_hex(elr); uart_puts("\n");
    while (1) ;   /* 内核还没有恢复现场的能力，异常后只能停机 */
}
