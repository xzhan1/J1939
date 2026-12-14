/*
 * Clibrary.h
 *
 *  Created on: 28 feb. 2023
 *      Author: Daniel Mårtensson
 *
 * 【为什么需要这个文件】协议栈要在单片机（老编译器，只支持 C89）和 PC（C99/C++）上都能编译。
 * C89 里没有 <stdint.h> 和 <stdbool.h>，所以这里手工“造”一套定长整型和 bool；
 * 编译器支持 C99 时，就直接用标准头文件。嵌入式项目里这种兼容层非常常见。
 */

#ifndef OPEN_SAE_J1939_C89_LIBRARY_H_
#define OPEN_SAE_J1939_C89_LIBRARY_H_

/* C standard library */
#include <time.h>										/* 后面 Diagnostics 层用 time() 打时间戳，所以在这里统一引入 */
#include <string.h>										/* memcpy / memset / strlen 等字符串与内存操作 */

#ifndef __cplusplus

/* In ANSI C (C89), the __STDC_VERSION__ is not defined */
#ifndef __STDC_VERSION__
#define __STDC_VERSION__ 199409L		/* STDC version of C89 standard */	/* 老编译器不定义这个宏，就当它是 C89（199409 = C94/C89 的修订号） */
#endif

/* C99 has the __STDC_VERSION 199901L */
#if __STDC_VERSION__ < 199901L									/* 编译器版本低于 C99：标准库没有定长整型，只能自己补 */
/* Standard signed int and unsigned int */
typedef unsigned char uint8_t;									/* 8 位无符号 */
typedef unsigned short uint16_t;								/* 16 位无符号（C89 下 short 至少 16 位） */
typedef unsigned int uint32_t;									/* 32 位无符号（32 位机上 int 就是 32 位） */
typedef signed char int8_t;										/* 8 位有符号 */
typedef signed short int16_t;									/* 16 位有符号 */
typedef signed int int32_t;										/* 32 位有符号 */

/* Standard bool */
typedef uint8_t bool;											/* C89 没有 bool，用 1 字节无符号整数顶替，省内存 */
#define true 1													/* 真 = 1 */
#define false 0													/* 假 = 0 */

#define SAE_J1939_INLINE										/* C89 没有 inline 关键字，展开成空，函数就变成普通函数 */

#else
/* C99 and above */
#include <stdbool.h>					/* For bool datatype */	/* C99 起有标准 bool，直接引入 */
#include <stdint.h>						/* For uint8_t, uint16_t and uint32_t */	/* C99 起有标准定长整型 */

#define SAE_J1939_INLINE inline									/* C99 支持 inline，允许把短函数内联展开以提速 */

#endif

#else

#define SAE_J1939_INLINE inline									/* C++ 里 inline 天然可用 */

#endif

#endif /* OPEN_SAE_J1939_C89_LIBRARY_H_ */