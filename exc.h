#ifndef EXC_H
#define EXC_H
#include "types.h"

/* 异常栈帧：异常发生时 exc.S 把全部现场按此布局存到栈上，
 * 然后把栈指针（即栈帧地址）作为参数传给 C 处理函数。
 * C 函数可以修改 frame->elr 来控制异常返回后从哪条指令继续。 */
typedef struct exc_frame {
    uint64_t elr;    /* +0   异常返回地址（可被 handler 调整） */
    uint64_t spsr;   /* +8   异常前的 PSTATE（处理器状态标志） */
    uint64_t x[31];  /* +16  x0 ~ x30，共 31 个通用寄存器 */
} exc_frame_t;

/* 同步异常的 C 级处理函数（exc.S 保存现场后调用）。
 * 正常返回后 exc.S 会恢复现场并 eret——异常"处理完毕继续运行"。
 * 无法处理的异常类别会在函数内部死循环，不会返回。 */
void exc_sync_handler(exc_frame_t* frame);

#endif
