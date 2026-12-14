/*
 * Diagnostics_Layer.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【J1939-73 诊断层】把所有 DM 报文的接口集中声明。一套 DM 报文的分工：
 *   DM1  0xFECA  当前活动故障码（周期广播，会亮灯）
 *   DM2  0xFECB  历史故障码（按需请求）
 *   DM3  0xFECC  清除历史故障码
 *   DM14 0xD900  内存读写请求（读 FLASH/EEPROM/RAM）
 *   DM15 0xD800  内存读写应答
 *   DM16 0xD700  二进制数据块（真正的数据搬运）
 * 上层的诊断仪基本就是按这个顺序一问一答地跑完整个流程。
 */

#ifndef SAE_J1939_73_DIAGNOSTICS_LAYER_SAE_J1939_73_DIAGNOSTICS_LAYER_H_
#define SAE_J1939_73_DIAGNOSTICS_LAYER_SAE_J1939_73_DIAGNOSTICS_LAYER_H_

/* The C standard library */
#include <string.h>													/* memset 用于清空 dm1/dm2/dm16 缓存 */

/* Enums and structs */
#include "../../Open_SAE_J1939/Structs.h"							/* 数据结构 */
#include "../SAE_J1939_Enums/Enum_Control_Byte.h"					/* 控制字节 */
#include "../SAE_J1939_Enums/Enum_DM1_DM2.h"						/* SPN/FMI 枚举表 */
#include "../SAE_J1939_Enums/Enum_DM14_DM15.h"						/* DM14/DM15 命令与状态码 */
#include "../SAE_J1939_Enums/Enum_Group_Function_Value.h"			/* ACK 组功能值 */
#include "../SAE_J1939_Enums/Enum_NAME.h"							/* NAME 常量 */
#include "../SAE_J1939_Enums/Enum_PGN.h"							/* PGN 编号 */
#include "../SAE_J1939_Enums/Enum_Send_Status.h"					/* 发送状态码 */

#ifdef __cplusplus
extern "C" {
#endif

/* DM1 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM1(J1939 *j1939, uint8_t DA);			/* 请求某 ECU 的当前故障码 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM1(J1939* j1939, uint8_t DA);		/* 把本机当前故障码发给 DA */
void SAE_J1939_Read_Response_Request_DM1(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t errors_dm1_active);	/* 解析收到的 DM1；最后一个参数是这条消息里的故障条数 */

/* DM2 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM2(J1939 *j1939, uint8_t DA);			/* 请求历史故障码 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM2(J1939 *j1939, uint8_t DA);		/* 把本机历史故障码发给 DA */
void SAE_J1939_Read_Response_Request_DM2(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t errors_dm1_active);	/* 解析收到的 DM2（形参名沿用 dm1，实际是 dm2 的条数） */

/* DM3 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM3(J1939 *j1939, uint8_t DA);			/* 请求对方清除历史故障 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM3(J1939 *j1939, uint8_t DA);		/* 执行清除并回一帧空 DM2 */

/* DM14 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM14(J1939 *j1939, uint8_t DA, uint16_t number_of_requested_bytes, uint8_t pointer_type, uint8_t command, uint32_t pointer, uint8_t pointer_extension, uint16_t key);	/* 发起一次内存读/写请求，参数较多是因为要把地址、长度、命令、密钥一次说清 */
ENUM_J1939_STATUS_CODES SAE_J1939_Read_Request_DM14(J1939 *j1939, uint8_t DA, uint8_t data[]);	/* 收到别人的内存读写请求，走硬件层执行并回 DM15/DM16 */

/* DM15 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Response_DM15(J1939 *j1939, uint8_t DA, uint16_t number_of_allowed_bytes, uint8_t status, uint32_t EDC_parameter, uint8_t EDCP_extention, uint16_t seed);	/* 发送内存访问应答 */
void SAE_J1939_Read_Response_DM15(J1939 *j1939, uint8_t SA, uint8_t data[]);			/* 解析收到的 DM15 应答 */

/* DM16 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Binary_Data_Transfer_DM16(J1939 *j1939, uint8_t DA, const uint8_t number_of_occurences, uint8_t raw_binary_data[]);	/* 发送一块二进制数据（最多 255 字节） */
void SAE_J1939_Read_Binary_Data_Transfer_DM16(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 接收数据块并存入 dm16.raw_binary_data */

#ifdef __cplusplus
}
#endif

#endif /* SAE_J1939_73_DIAGNOSTICS_LAYER_SAE_J1939_73_DIAGNOSTICS_LAYER_H_ */