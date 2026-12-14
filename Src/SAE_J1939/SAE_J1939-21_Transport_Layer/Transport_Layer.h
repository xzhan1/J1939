/*
 * Transport_Layer.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【J1939-21 传输层】解决“一帧只能装 8 字节，可我要发 100 字节”的问题。
 * 四种报文：
 *   ACK      (0xE800) 应答：我收到了 / 我拒绝 / 我忙
 *   REQUEST  (0xEA00) 请求：请把你某个 PGN 的数据发给我
 *   TP.CM    (0xEC00) 连接管理：协商“要发多少包、每轮发几包、发完了吗”
 *   TP.DT    (0xEB00) 数据传送：真正装 7 字节/包的数据帧
 * 多帧流程（点对点 RTS/CTS）：
 *   发送方 TP.CM(RTS) → 接收方 TP.CM(CTS) → 发送方 TP.DT×N → 接收方 TP.CM(EOM_ACK)
 * 广播流程（BAM）：发送方 TP.CM(BAM) 后直接连发 TP.DT，不等应答。
 */

#ifndef SAE_J1939_21_TRANSPORT_LAYER_SAE_J1939_21_TRANSPORT_LAYER_H_
#define SAE_J1939_21_TRANSPORT_LAYER_SAE_J1939_21_TRANSPORT_LAYER_H_

/* Enums and structs */
#include "../../Open_SAE_J1939/Structs.h"							/* 数据结构 */
#include "../SAE_J1939_Enums/Enum_Control_Byte.h"					/* ACK 和 TP.CM 用的控制字节（接受/拒绝/RTS/CTS/EOM/ABORT） */
#include "../SAE_J1939_Enums/Enum_DM1_DM2.h"						/* SPN/FMI 枚举，诊断层与这里共用 */
#include "../SAE_J1939_Enums/Enum_DM14_DM15.h"						/* DM14/DM15 的状态码枚举 */
#include "../SAE_J1939_Enums/Enum_Group_Function_Value.h"			/* ACK 里“为什么拒绝”的组功能值 */
#include "../SAE_J1939_Enums/Enum_NAME.h"							/* NAME 相关常量 */
#include "../SAE_J1939_Enums/Enum_PGN.h"							/* 所有用到的 PGN 编号 */
#include "../SAE_J1939_Enums/Enum_Send_Status.h"					/* 发送函数的返回值：OK / 错误 / 忙 / 分包发送中 */

/* Layers */
#include "../../Hardware/Hardware.h"								/* CAN_Send_Message 等硬件发送接口 */

#ifdef __cplusplus
extern "C" {														/* C++ 下按 C 规则链接 */
#endif


/* Acknowledgement */
void SAE_J1939_Read_Acknowledgement(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析收到的 ACK：把控制字节、组功能值、被应答的 PGN 存进 from_other_ecu_acknowledgement */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Acknowledgement(J1939 *j1939, uint8_t DA, uint8_t control_byte, uint8_t group_function_value, uint32_t PGN_of_requested_info);	/* 组装并发出一帧 ACK；返回发送结果 */

/* Request */
void SAE_J1939_Read_Request(J1939 *j1939, uint8_t SA, uint8_t data[]);			/* 解析收到的 REQUEST：看对方要哪个 PGN，然后自动调用对应的“应答发送”函数 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request(J1939 *j1939, uint8_t DA, uint32_t PGN_code);	/* 主动向 DA 索取 PGN_code 这组数据（这是应用里最常用的一个函数） */

/* Transport Protocol Connection Management */
void SAE_J1939_Read_Transport_Protocol_Connection_Management(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析 TP.CM：按控制字节推进“发送方/接收方”两个状态机 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Transport_Protocol_Connection_Management(J1939 *j1939, uint8_t DA);	/* 根据当前状态发出 TP.CM（RTS / CTS / EOM_ACK / ABORT） */

/* Transport Protocol Data Transfer */
void SAE_J1939_Read_Transport_Protocol_Data_Transfer(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t DLC);	/* 解析 TP.DT：把 7 字节数据贴到缓冲区正确位置，收齐后置位完成标志 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Transport_Protocol_Data_Transfer(J1939 *j1939, uint8_t DA);	/* 按协商好的窗口连发若干 TP.DT 数据包 */

static SAE_J1939_INLINE uint8_t SAE_J1939_Transport_Protocol_GetNumberOfPackages(uint16_t total_message_size_being_transmitted) {
	return total_message_size_being_transmitted % 7 > 0 ? total_message_size_being_transmitted / 7 + 1 : total_message_size_being_transmitted / 7; /* Rounding up */	/* 每包 7 字节有效数据，除不尽要向上取整，例如 100 字节 = 15 包（14 包 98 字节 + 1 包 2 字节） */
}

#ifdef __cplusplus
}
#endif

#endif /* SAE_J1939_21_TRANSPORT_LAYER_SAE_J1939_21_TRANSPORT_LAYER_H_ */