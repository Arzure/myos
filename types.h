#ifndef TYPES_H
#define TYPES_H

/* 自定义的定宽整数类型。
 * 内核代码不依赖标准库（-nostdinc），所以 stdint.h 用不了，
 * 必须自己定义。这里利用 AArch64 上 long 恒为 64 位的特性。 */

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef unsigned long  uint64_t;

typedef signed char    int8_t;
typedef signed short   int16_t;
typedef signed int     int32_t;
typedef signed long    int64_t;

#endif
