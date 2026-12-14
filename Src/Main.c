/*
 * Main.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【阅读顺序建议】先看本文件了解协议栈怎么被调用，再看 Structs.h 了解数据结构，
 * 然后顺着 Listen_For_Messages.c → SAE_J1939-21 传输层 → 各层业务文件 往下读。
 *
 * 【本文件在做什么】
 * 在一个进程里创建两个 J1939 结构体，把它们当成两台真实 ECU，
 * 让 ECU2 向 ECU1 索取“软件标识 PGN 0xFEDA”，ECU1 应答，
 * 最后打印 ECU2 收到的结果。真实 CAN 总线上不需要手动轮流调用，
 * 只要在 CAN 接收中断里调用一次 Open_SAE_J1939_Listen_For_Messages() 即可。
 */

#include <stdio.h>                                      /* 用到 printf，需要标准输入输出库 */

 /* Include Open SAE J1939 */
#include "Open_SAE_J1939/Open_SAE_J1939.h"              /* 协议栈总头文件，一次包含传输层/应用层/诊断层/网络管理与硬件接口的声明 */

int main() {

	/* Create our J1939 structure with two ECU */
	J1939 j1939_1 = { 0 };                              /* 1 号 ECU 的全部运行状态；{0} 表示逐字节清零，防止出现随机值 */
	J1939 j1939_2 = { 0 };                              /* 2 号 ECU 的全部运行状态，同理清零 */

	/* Important to sent all non-address to 0xFF - Else we cannot use ECU address 0x0 */
	uint8_t i;                                          /* 通用循环计数器；C89 要求变量声明在语句块最前面，所以统一提到开头 */
	for (i = 0; i < 255; i++) {                         /* 255 是数组 other_ECU_address 的长度，逐个初始化 */
		j1939_1.other_ECU_address[i] = 0xFF;            /* 0xFF 表示“该槽位没有 ECU”；若不置 0xFF，0x00 会被人为是一台地址为 0 的 ECU */
		j1939_2.other_ECU_address[i] = 0xFF;            /* 两台 ECU 都要做同样的初始化 */
	}

	/* Set the ECU address */
	j1939_1.information_this_ECU.this_ECU_address = 0xA2;	/* 本机地址范围 0~253；254 = 空地址(未声明成功)，255 = 全局广播地址，都不能拿来当本机地址 */
	j1939_2.information_this_ECU.this_ECU_address = 0x90;	/* 2 号 ECU 用 0x90 作为自己的源地址 */

	/* Set the Software Identification */
	j1939_1.information_this_ECU.this_identifications.software_identification.number_of_fields = 15;	/* 告诉协议栈：这串软件标识有 15 个字节 */
	char text[15] = "SAE J1939!!!";                     /* 准备写入的软件标识内容，正好 15 字节（含 3 个感叹号，不够 15 位时后面自动补 '\0'） */
	for (i = 0; i < 15; i++) {                          /* 逐字节搬运，因为结构体里存的是 uint8_t 数组，不是 char 字符串 */
		j1939_1.information_this_ECU.this_identifications.software_identification.identifications[i] = (uint8_t)text[i];	/* 显式强转成 uint8_t，避免编译器警告 */
	}
	/* Request Software Identification from ECU 2 to ECU 1 */
	SAE_J1939_Send_Request(&j1939_2, 0xA2, PGN_SOFTWARE_IDENTIFICATION);	/* 由 0x90 发出 PGN 0xEA00(请求)，目标地址 0xA2，询问 0xFEDA 这组数据 */

	/* Response request from ECU 1 perspective - Don't worry, in real CAN applications you don't need this mess. */
	Open_SAE_J1939_Listen_For_Messages(&j1939_1);       /* 第 1 次“收报文”：ECU1 收到上面的请求，内部会把待应答的任务准备好 */
	Open_SAE_J1939_Listen_For_Messages(&j1939_2);       /* ECU2 也轮询一次，正常情况下此时没有新报文 */
	Open_SAE_J1939_Listen_For_Messages(&j1939_1);       /* ECU1 再次轮询，把应答（可能是多帧，走 TP 传输协议）真正发出去 */

	/* Read response request from ECU 1 to ECU 2 */
	for (i = 0; i < 15; i++) {                          /* 多帧传输一帧最多 7 字节有效数据，15 字节需要几轮往返，这里多轮几次确保收完 */
		Open_SAE_J1939_Listen_For_Messages(&j1939_2);   /* ECU2 处理收到的 TP.CM / TP.DT 帧，把数据拼起来 */
		Open_SAE_J1939_Listen_For_Messages(&j1939_1);   /* ECU1 处理 ECU2 发来的流控帧(CTS)，继续/停止发送 */
	}

	/* Display what ECU 2 got */
	printf("Number of fields = %i\nIdentifications = %s\nFrom ECU address = 0x%X", j1939_2.from_other_ecu_identifications.software_identification.number_of_fields, j1939_2.from_other_ecu_identifications.software_identification.identifications, j1939_2.from_other_ecu_identifications.software_identification.from_ecu_address);	/* 打印：字段长度、标识内容、以及这份数据是哪个地址的 ECU 发来的 */

	return 0;                                           /* 正常退出，返回 0 给操作系统 */
}