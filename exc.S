/* ============================================================
 * exc.S —— 异常向量表（异常发生后 CPU 第一时间跳到这里）
 *
 * CPU 发生异常（svc 系统调用、缺页、未定义指令、中断……）时，
 * 硬件会自动跳到 VBAR_EL1 指向的这张表里的固定位置，
 * 不会经过任何软件查找过程——位置是硬件规定死的。
 *
 * AArch64 向量表布局：共 16 个表项，每项固定占 0x80（128）字节：
 *   - 4 种异常类型：sync(同步异常) / IRQ(中断) / FIQ / SError(系统错误)
 *   - 4 种触发来源：当前 EL 用 SP_ELx / 当前 EL 用 SP_EL0 /
 *                   来自低 EL 的 AArch64 代码 / 来自低 EL 的 AArch32 代码
 *   4 × 4 = 16 项，每项 0x80 字节，整张表 0x800 字节。
 * 硬件要求表本身必须 0x800（2KB）对齐，否则写入 VBAR_EL1 无效。
 * ============================================================ */

.section ".text.boot", "ax"
/* "ax" 不是名字，是这个段的属性标志：
 *   a = alloc     运行时这段要占内存（必须被加载）
 *   x = execute   内容是指令，可被 CPU 取指执行
 * 与 boot.S 同段名的段会被链接脚本收集到一起，排在最前面。
 * 注：GNU as 对以 .text 开头的段名会自动加上 ax，
 *     这里显式写出更明确，换汇编器也不会出问题。 */
.balign 2048                  /* 硬件要求：向量表必须 2KB 对齐 */
.global exception_vector_table
exception_vector_table:

    /* ---- 第 1 组：当前 EL（内核自己）+ SP_ELx ----
     * 内核态的异常全部走这一组。目前只有第 1 项有真处理，
     * 其余三类的 handler 都是"打印一个 D 然后死循环"。 */
    .balign 0x80              /* 硬件要求：每个表项 0x80 字节对齐 */
    b sync_el1_handler        /* sync：同步异常（本项目的 svc 会落到这里） */
    .balign 0x80
    b default_handler         /* IRQ：普通中断，尚未实现 */
    .balign 0x80
    b default_handler         /* FIQ：快速中断，尚未实现 */
    .balign 0x80
    b default_handler         /* SError：系统错误，尚未实现 */

    /* ---- 第 2 组：当前 EL + SP_EL0 ----
     * 当前内核只用 SP_EL1，这一组暂时用不到，全部接默认处理。 */
    .balign 0x80
    b sync_el1_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler

    /* ---- 第 3 组：低 EL 的 AArch64 代码（用户态程序触发） ---- */
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler

    /* ---- 第 4 组：低 EL 的 AArch32 代码（32 位程序触发） ---- */
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler
    .balign 0x80
    b default_handler

/* ============================================================
 * sync_el1_handler —— 同步异常的汇编入口
 *
 * 1. 先用最原始的方式往串口写一个字符 'S'（0x53）和换行，
 *    作为"异常确实进来了"的最直观信号。此时不检查 FIFO
 *    是否为空，因为异常处理早期越简单越可靠。
 * 2. 读出两个关键寄存器传给 C 函数 exc_sync_handler()：
 *      ESR_EL1 —— 异常原因综合症寄存器（记录发生了什么异常）
 *      ELR_EL1 —— 异常返回地址（记录异常发生在哪条指令附近）
 * 3. exc_sync_handler 打印完信息后返回，这里再 b . 死循环
 *    （简单内核无法"修复"异常后继续运行，只能停在这里）。
 * ============================================================ */
sync_el1_handler:
    movz    x1, #0x0900, lsl #16   /* x1 = 0x09000000，即 UART0 基地址 */
    mov     w0, #0x53              /* 0x53 = 字符 'S'（Sync 的首字母） */
    str     w0, [x1]               /* 直接写 UART_DR 发送，不做任何检查 */
    mov     w0, #0x0A              /* 0x0A = 换行符 */
    str     w0, [x1]
    mrs     x0, esr_el1            /* x0 = 异常原因 */
    mrs     x1, elr_el1            /* x1 = 异常返回地址 */
    bl      exc_sync_handler       /* 调 C 函数（exc.c），x0/x1 就是它的两个参数 */
    b       .                      /* C 函数返回后死循环：b . = 跳转到自己这一行 */

/* ============================================================
 * default_handler —— 未实现异常类型的兜底处理
 *
 * 打印一个 'D'（0x44，Default 的首字母）然后死循环。
 * 以后在 QEMU 里看到孤零零一个 D，就知道是掉进了
 * 没实现的异常类型（比如 IRQ）。
 * ============================================================ */
default_handler:
    movz    x1, #0x0900, lsl #16   /* UART0 基地址，同上 */
    mov     w0, #0x44              /* 0x44 = 字符 'D' */
    str     w0, [x1]
    mov     w0, #0x0A              /* 换行 */
    str     w0, [x1]
    b       .                      /* 死循环 */

.ltorg                       /* 字面量池声明，保证汇编器行为正确 */
