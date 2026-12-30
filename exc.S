/* ============================================================
 * exc.S —— 异常向量表 + 保存/恢复现场（异常发生后 CPU 第一时间跳到这里）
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
     * 内核态的异常全部走这一组。sync 有完整的保存/恢复现场实现，
     * 其余三类暂时是"打印一个 D 然后死循环"的兜底。 */
    .balign 0x80              /* 硬件要求：每个表项 0x80 字节对齐 */
    b sync_el1_handler        /* sync：同步异常（svc / 未定义指令 / 数据异常都算） */
    .balign 0x80
    b default_handler         /* IRQ：普通中断，尚未实现（定时器实验时启用） */
    .balign 0x80
    b default_handler         /* FIQ：快速中断，尚未实现 */
    .balign 0x80
    b default_handler         /* SError：系统错误，尚未实现 */

    /* ---- 第 2 组：当前 EL + SP_EL0 ----
     * 当前内核只用 SP_EL1，这一组暂时用不到。 */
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
 * sync_el1_handler —— 同步异常的完整处理路径
 *
 * 三段式：保存现场 → C 函数分类处理 → 恢复现场 + eret 返回
 *
 * 栈帧布局（共 272 字节，16 字节对齐，见 exc.h 的 exc_frame_t）：
 *   [sp+0]   elr_el1   异常返回地址（C 函数可能修改它）
 *   [sp+8]   spsr_el1  异常前的处理器状态
 *   [sp+16+8*i]  xi    x0 ~ x29，成对存放
 *   [sp+256] x30       链接寄存器（lr）
 *
 * 为什么栈帧要在栈上而不是固定内存？
 * 异常可能嵌套（处理中又出异常），栈天然支持层层嵌套。
 * ============================================================ */
sync_el1_handler:
    /* ---- 第 1 段：保存全部现场 ----
     * 异常刚发生时，x0~x30 全是"被打断的程序"的活数据，
     * 一个都不能丢——C 函数想怎么用寄存器都随意，
     * 反正返回前我们会从栈帧里全部还原。 */
    sub     sp, sp, #272          /* 先跳过整个栈帧（272 = 264 有效 + 8 填充，保持 16 对齐） */
    stp     x0,  x1,  [sp, #16]   /* stp = store pair，一次存两个寄存器 */
    stp     x2,  x3,  [sp, #32]
    stp     x4,  x5,  [sp, #48]
    stp     x6,  x7,  [sp, #64]
    stp     x8,  x9,  [sp, #80]
    stp     x10, x11, [sp, #96]
    stp     x12, x13, [sp, #112]
    stp     x14, x15, [sp, #128]
    stp     x16, x17, [sp, #144]
    stp     x18, x19, [sp, #160]
    stp     x20, x21, [sp, #176]
    stp     x22, x23, [sp, #192]
    stp     x24, x25, [sp, #208]
    stp     x26, x27, [sp, #224]
    stp     x28, x29, [sp, #240]
    str     x30, [sp, #256]
    mrs     x16, elr_el1          /* 现在才敢借用 x16 当临时寄存器（原值已存好） */
    str     x16, [sp, #0]         /* 保存返回地址 */
    mrs     x16, spsr_el1         /* 保存处理器状态 */
    str     x16, [sp, #8]

    /* ---- 第 2 段：交给 C 函数分类处理 ----
     * x0 = 栈帧指针。C 函数读 ESR 判断异常类别、打印信息，
     * 需要跳过出错指令时直接改 frame->elr，然后正常 return。 */
    mov     x0, sp
    bl      exc_sync_handler

    /* ---- 第 3 段：恢复现场 + eret ----
     * 恢复有个顺序陷阱：写 elr/spsr 需要临时寄存器，
     * 但如果先用了 x16 再恢复 x16，写 elr 时 x16 已被还原的旧值覆盖。
     * 解法：先把 elr/spsr 读进 x16/x17，恢复其余寄存器，
     * 写完 elr/spsr 之后，最后才从栈帧还原 x16/x17 本尊。 */
    ldr     x16, [sp, #0]         /* x16 = （可能被 C 函数调整过的）返回地址 */
    ldr     x17, [sp, #8]         /* x17 = 保存的处理器状态 */
    ldp     x0,  x1,  [sp, #16]
    ldp     x2,  x3,  [sp, #32]
    ldp     x4,  x5,  [sp, #48]
    ldp     x6,  x7,  [sp, #64]
    ldp     x8,  x9,  [sp, #80]
    ldp     x10, x11, [sp, #96]
    ldp     x12, x13, [sp, #112]
    ldp     x14, x15, [sp, #128]
    /* 注意：这里故意跳过 x16/x17（144 处）——它们正被临时征用 */
    ldp     x18, x19, [sp, #160]
    ldp     x20, x21, [sp, #176]
    ldp     x22, x23, [sp, #192]
    ldp     x24, x25, [sp, #208]
    ldp     x26, x27, [sp, #224]
    ldp     x28, x29, [sp, #240]
    ldr     x30, [sp, #256]
    msr     elr_el1, x16          /* 告诉 eret 回到哪条指令 */
    msr     spsr_el1, x17         /* 告诉 eret 恢复到什么状态（EL1、屏蔽中断等） */
    ldp     x16, x17, [sp, #144]  /* 现在才恢复 x16/x17 的原值 */
    add     sp, sp, #272          /* 释放栈帧 */
    eret                          /* 异常返回：回到被打断处，恍如无事发生 */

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
