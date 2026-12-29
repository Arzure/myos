/* ============================================================
 * boot.S —— 启动汇编（内核执行的第一段代码）
 *
 * QEMU 把内核加载到内存后，CPU 从 _start 开始执行。
 * 执行顺序（按跳转接力，不是文件从上到下的顺序！）：
 *   _start → 多核分流 → eret"伪返回"跳到 set_stack
 *   → 设栈/清 BSS → 装向量表 → bl kmain() 进 C 世界
 * 这段代码做 4 件事：
 *   1. 只让 0 号 CPU 核心继续启动，其他核心原地休眠
 *   2. 把 CPU 从 EL2 降到 EL1（操作系统内核该待的层级）
 *   3. 设置栈指针、清零 BSS 段
 *   4. 设置异常向量表，然后跳转到 C 代码的 kmain()
 *
 * 汇编标签说明：`1:` `2:` 是局部数字标签；
 * `b 1b` 中的 b = backward（向前找），`cbz x0, 2f` 中的 f = forward（向后找）。
 * ============================================================ */

.section ".text.boot"   /* 放进 .text.boot 段；链接脚本 kernel.ld 保证它排在最前面。
                           GNU as 对 .text 开头的段名自动给 ax 属性（alloc+可执行） */
.global _start          /* _start 是整个内核的入口符号（kernel.ld 里 ENTRY(_start)） */

_start:
    /* ---- 第 1 步：多核过滤，只留 0 号核心 ----
     * QEMU virt 机器默认启动 4 个核心，4 个核心都会从这里开始跑。
     * 如果不拦住，4 个核心会重复初始化硬件，把内存写乱。 */
    mrs     x0, mpidr_el1      /* 读多核亲和寄存器，低 2 位是核心 ID */
    and     x0, x0, #3         /* 取出核心 ID（0/1/2/3） */
    cbz     x0, 2f             /* 是 0 号核心？是就跳到标签 2 继续启动 */
1:  wfe                        /* 其他核心：进入低功耗等待状态 */
    b       1b                 /* 原地死循环，永远不再往下走 */

2:
    /* ---- 第 2 步：从 EL2 降到 EL1 ----
     * QEMU 把 CPU 启动在 EL2（虚拟机监控器层级），
     * 而内核应该运行在 EL1。
     * 降级套路：伪造一次"异常返回"（eret），让 CPU 以为
     * 是从异常中返回到 EL1 的 set_stack 处继续执行。 */
    mrs     x0, CurrentEL      /* 读当前异常层级；原始值存放在 bits[3:2]：
                                  EL1=0x4, EL2=0x8, EL3=0xc */
    lsr     x0, x0, #2         /* 右移 2 位得到层级编号：EL1→1, EL2→2, EL3→3 */
    cmp     x0, #2
    b.ne    set_stack          /* 不在 EL2（比如已在 EL1）就跳过降级 */

    ldr     x0, =0x80000000    /* HCR_EL2 bit31 (RW)=1：让 EL1 运行在 AArch64（64位）状态 */
    msr     hcr_el2, x0
    mov     x0, #0x3c5         /* 伪造的返回现场：屏蔽全部中断 + 返回到 EL1 + 使用 SP_EL1 */
    msr     spsr_el2, x0
    adr     x0, set_stack      /* 伪造的返回地址：eret 后落到 set_stack */
    msr     elr_el2, x0
    eret                       /* 异常返回——CPU 就此降到 EL1 */

set_stack:
    /* ---- 第 3 步：设置栈 + 清零 BSS ---- */
    msr     spsel, #1          /* 让 EL1 使用专属栈指针 SP_EL1，而不是共享的 SP_EL0 */
    ldr     x0, =__stack_top   /* 栈顶地址由 kernel.ld 计算（预留了 64KB）。
                                  =x 是伪指令：4 字节的指令装不下 8 字节的地址，
                                  汇编器在代码后面挖一个 8 字节格子存这个值，
                                  指令里只记"格子离我多远"；
                                  链接时链接器把真实地址填进格子 */
    mov     sp, x0

    /* C 语言规定：未初始化的全局变量（.bss 段）必须全是 0，
     * 但上电后内存内容是随机的，所以要手动逐个清零。
     * __bss_start / __bss_size 由 kernel.ld 导出。 */
    ldr     x0, =__bss_start
    ldr     w1, =__bss_size    /* .bss 的长度，单位是 8 字节 */
3:  cbz     w1, 4f             /* 计数为 0，清完了，跳到标签 4 */
    str     xzr, [x0], #8      /* 往 [x0] 写 0，然后 x0 后移 8 字节 */
    sub     w1, w1, #1
    cbnz    w1, 3b             /* 没清完就继续循环 */

4:
    /* ---- 第 4 步：安装异常向量表 ----
     * 之后任何异常（svc 系统调用、缺页、未定义指令……）发生时，
     * CPU 都会自动跳到向量表里对应的表项。
     * 向量表本体定义在 exc.S。 */
    ldr     x0, =exception_vector_table
    msr     vbar_el1, x0       /* VBAR_EL1 = EL1 的向量表基地址寄存器 */
    isb                        /* 指令同步屏障：确保上面的系统寄存器修改立即生效 */

    bl      kmain              /* 跳进 C 世界！kernel.c 里的主函数 */

5:  wfe                        /* kmain 正常不会返回；万一返回就原地休眠 */
    b       5b

.ltorg                       /* 让汇编器在附近放置字面量池，ldr =xxx 才能正常工作 */
