# ============================================================
# Makefile —— 一键编译和运行
#
# 常用命令：
#   make        编译出 myos.elf（带调试符号的 ELF）和 myos.img（裸二进制）
#   make run    用 QEMU 启动内核（Ctrl+A 再按 X 退出 QEMU）
#   make clean  清理编译产物
#
# 注意：如果提示找不到 aarch64-none-elf-gcc，先把工具链加进 PATH：
#   export PATH=/opt/arm-gnu-toolchain-14.3.rel1-x86_64-aarch64-none-elf/bin:$PATH
# ============================================================

# 把 make 命令的前缀从默认的 Tab 改成 '>'，
# 避免 Tab 和空格混用导致的 "missing separator" 报错
.RECIPEPREFIX = >

# 交叉编译工具链（在 x86 电脑上编译出 ARM64 程序，所以要"交叉"）
CC      = aarch64-none-elf-gcc
OBJCOPY = aarch64-none-elf-objcopy

# 编译选项说明：
#   -O2                 开优化
#   -ffreestanding      独立环境：代码不依赖 C 标准库也能运行（没有操作系统的世界）
#   -nostdinc           不搜索系统头文件目录（没有 libc 可用）
#   -nostdlib           不链接 C 标准库和默认启动文件（没有 main、没有 crt0）
#   -Wall               打开所有常见警告
#   -march=armv8-a      目标架构：ARMv8-A（64 位 ARM）
#   -mgeneral-regs-only 只用通用寄存器：不用浮点/SIMD 寄存器，
#                       这样异常处理就不用保存恢复浮点上下文，简单很多
CFLAGS  = -O2 -ffreestanding -nostdinc -nostdlib -Wall \
          -march=armv8-a -mgeneral-regs-only

SRCS = boot.S exc.S kernel.c uart.c exc.c

all: myos.elf myos.img

# 一步完成编译+链接：-T kernel.ld 指定自定义链接脚本
myos.elf: $(SRCS) kernel.ld
> $(CC) $(CFLAGS) -T kernel.ld -o $@ $(SRCS)

# objcopy 把 ELF 里的代码数据原样抽出来变成纯二进制（去掉 ELF 头等包装）
myos.img: myos.elf
> $(OBJCOPY) -O binary $< $@

# 运行内核：
#   -M virt         QEMU 内置的 ARM64 虚拟机（串口在 0x09000000）
#   -cpu cortex-a53 模拟 Cortex-A53 核心
#   -nographic      不弹图形窗口，串口输入输出全部接到当前终端
#   -kernel myos.elf  把 ELF 加载到 0x40000000 并从入口开始执行
run: myos.img
> qemu-system-aarch64 -M virt -cpu cortex-a53 -nographic -kernel myos.elf

clean:
> rm -f myos.elf myos.img
