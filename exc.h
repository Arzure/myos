#ifndef EXC_H
#define EXC_H
#include "types.h"

/* 同步异常的 C 级处理函数（exc.S 的汇编 handler 调用进来）。
 * esr：异常原因综合症寄存器 ESR_EL1 的值，高 6 位是异常类别；
 * elr：异常返回地址 ELR_EL1 的值，用于定位出错指令。 */
void exc_sync_handler(uint64_t esr, uint64_t elr);

#endif
