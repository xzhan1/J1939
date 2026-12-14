/*
 * Network_Management_Layer.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【J1939-81 网络管理层】核心问题是：CAN 只有 254 个可用地址，多台 ECU 上电时谁用哪个？
 * 解决机制：
 *   1) 每个 ECU 有一个 64 位 NAME（含制造商、功能、序列号…），声明地址时广播出去；
 *   2) 两个 ECU 抢同一地址时，NAME 数值小的赢，输的那个改用一个空闲地址；
 *   3) 网络上还可以用“命令式地址”(0xFED8) 强制某台 ECU 换地址；
 *   4) 实在拿不到地址的 ECU 用 254（空地址）并发出“地址不能声明”报文。
 *
 * 关键 PGN：
 *   0xEE00 地址声明 / 请求（NAME 广播）
 *   0xFED8 命令式地址（内容较长，走 TP 传输）
 *   PF=0x02 地址删除（非标准，部分厂家扩展）
 */

#ifndef SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_H_
#define SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_H_

/* The C standard library */
#include <string.h>													/* memset 等 */

/* Enums and structs */
#include "../../Open_SAE_J1939/Structs.h"							/* 数据结构 */
#include "../SAE_J1939_Enums/Enum_Abort_Reason.h"					/* TP 中止原因 */
#include "../SAE_J1939_Enums/Enum_Abort_Sender.h"					/* TP 中止发起方 */
#include "../SAE_J1939_Enums/Enum_Control_Byte.h"					/* 控制字节 */
#include "../SAE_J1939_Enums/Enum_DM1_DM2.h"						/* SPN/FMI */
#include "../SAE_J1939_Enums/Enum_DM14_DM15.h"					/* DM14/DM15 */
#include "../SAE_J1939_Enums/Enum_Group_Function_Value.h"			/* ACK 组功能值 */
#include "../SAE_J1939_Enums/Enum_NAME.h"							/* NAME 字段的位宽/掩码 */
#include "../SAE_J1939_Enums/Enum_PGN.h"							/* PGN 编号 */
#include "../SAE_J1939_Enums/Enum_Send_Status.h"					/* 发送状态码 */

#ifdef __cplusplus
extern "C" {
#endif

/* Address claimed */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Address_Claimed(J1939 *j1939, uint8_t DA);	/* 请求某个地址（或 0xFF 全网）广播它的 NAME，用来“发现”对方 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Address_Claimed(J1939 *j1939);			/* 广播本机 NAME + 地址，即“地址声明” */
void SAE_J1939_Read_Response_Request_Address_Claimed(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 收到别人的 NAME，处理地址冲突、更新地址表 */

/* Address not claimed */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Address_Not_Claimed(J1939 *j1939);					/* 发出“我无法声明地址”（源地址用 254） */
void SAE_J1939_Read_Address_Not_Claimed(J1939 *j1939, uint8_t SA, uint8_t data[]);			/* 收到别人的“无法声明地址”报文，做计数 */

/* Commanded address */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Commanded_Address(J1939 *j1939, uint8_t DA, uint8_t new_ECU_address, uint32_t identity_number, uint16_t manufacturer_code, uint8_t function_instance, uint8_t ECU_instance, uint8_t function, uint8_t vehicle_system, uint8_t arbitrary_address_capable, uint8_t industry_group, uint8_t vehicle_system_instance);	/* 命令对方改用新地址 + 新 NAME（参数多，因为要重写整个 NAME） */
void SAE_J1939_Read_Commanded_Address(J1939 *j1939, uint8_t data[]);						/* 收到命令式地址报文，改写本机 NAME 与地址 */

/* Delete address */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Address_Delete(J1939 *j1939, uint8_t DA, uint8_t old_ECU_address);	/* 通知全网某地址已失效（非 SAE 标准，厂家扩展） */
void SAE_J1939_Read_Address_Delete(J1939 *j1939, uint8_t data[]);							/* 处理地址删除，把该地址从地址表里抹掉 */

#ifdef __cplusplus
}
#endif

#endif /* SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_SAE_J1939_81_NETWORK_MANAGEMENT_LAYER_H_ */