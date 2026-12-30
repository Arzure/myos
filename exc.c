/* ============================================================
 * exc.c —— 异常分类处理（C 部分）
 *
 * exc.S 已把全部现场保存到栈上并把栈帧指针传进来。
 * 本文件的职责：
 *   1. 读 ESR_EL1，取出高 6 位 EC 字段判断异常类别
 *   2. 按类别打印详细信息（SVC 的系统调用号、数据异常的出错地址等）
 *   3. 对"可以继续运行"的异常，调整 frame->elr 后返回；
 *      对"无法处理"的异常，死循环停机。
 * 正常返回后 exc.S 会恢复现场并 eret——异常处理完毕继续运行。
 *
 * EC 字段速查（AArch64，本内核实测过的值）：
 *   0x15 = SVC：AArch64 状态下的系统调用（低 16 位 ISS = svc 的 imm16）
 *   0x00 = Unknown/Uncategorized：未定义指令（QEMU 对 UDEF 报这个）
 *   0x25 = Data Abort 当前 EL：数据访问异常（缺页/总线错误），
 *          ISS 低 6 位 DFSC 细分原因，出错地址在 FAR_EL1
 * ============================================================ */

#include "types.h"
#include "exc.h"
#include "uart.h"

/* 打印 16 进制，带 0x 前缀 */
static void print_hex(uint64_t v) {
    uart_puts("0x");
    for (int i = 60; i >= 0; i -= 4) {         /* 从最高 4 位到最低 4 位，共 16 个 nibble */
        uint64_t d = (v >> i) & 0xF;           /* 取出当前 4 位 */
        uart_putc(d < 10 ? '0' + (char)d : 'a' + (char)d - 10);  /* 转成字符输出 */
    }
}

/* 读系统寄存器必须用内联汇编（C 语法里没有 mrs），
 * 具体读取在下面各分支内按需完成（esr_el1 / far_el1）。 */

void exc_sync_handler(exc_frame_t* frame) {
    uint64_t esr;
    __asm__ volatile("mrs %0, esr_el1" : "=r"(esr));   /* 异常原因综合症寄存器 */

    uint64_t ec  = (esr >> 26) & 0x3F;   /* 高 6 位：异常类别 Exception Class */
    uint64_t iss = esr & 0x1FFFFFF;      /* 低 25 位：类别相关附加信息 */

    uart_puts("\n[EXC] sync, EC="); print_hex(ec);
    uart_puts("  ESR="); print_hex(esr); uart_puts("\n");

    if (ec == 0x15) {
        /* ---- SVC 系统调用 ----
         * svc #imm 的 imm16 被硬件记录在 ISS 低 16 位。
         * ELR 已指向 svc 的下一条指令（AArch64 对 SVC 的规定），
         * 不需要调整，eret 后自然继续。 */
        uart_puts("  class: SVC (syscall), imm16 = "); print_hex(iss & 0xFFFF);
        uart_puts("\n  elr untouched -> eret resumes after svc\n");
    } else if (ec == 0x25) {
        /* ---- Data Abort（当前 EL 数据访问异常）----
         * 出错的访问地址在 FAR_EL1；ISS 低 6 位 DFSC 是细分原因
         * （0x10 = 同步外部总线错误等）。ELR 指向出错的访存指令本身，
         * 这里 +4 跳过它继续运行——真实内核会先"修复原因"再重试该指令，
         * 演示内核没能力修复，选择跳过。 */
        uint64_t far;
        __asm__ volatile("mrs %0, far_el1" : "=r"(far));   /* Fault Address Register */
        uart_puts("  class: DATA ABORT (current EL)\n");
        uart_puts("  FAR="); print_hex(far);
        uart_puts("  DFSC="); print_hex(esr & 0x3F); uart_puts("\n");
        frame->elr += 4;                                   /* 跳过出错的访存指令 */
        uart_puts("  elr += 4 -> skip faulting instruction\n");
    } else if (ec == 0x00) {
        /* ---- Unknown / 未定义指令 ----
         * QEMU 把未定义指令报为 Uncategorized（EC=0）。
         * ELR 指向那条非法指令本身，+4 跳过它。 */
        uart_puts("  class: UNKNOWN (undefined instruction?)\n");
        frame->elr += 4;                                   /* 跳过非法指令 */
        uart_puts("  elr += 4 -> skip bad instruction\n");
    } else {
        /* ---- 其他类别：本内核还没有处理能力，停机观察 ----
         * 不返回 → exc.S 的恢复代码不会执行 → 内核停在这里。 */
        uart_puts("  class: UNHANDLED, halt.\n");
        while (1) ;
    }
}
