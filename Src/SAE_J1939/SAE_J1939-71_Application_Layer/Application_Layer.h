/*
 * Application_Layer.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【J1939-71 应用层】规范的“数据字典”部分：定义每个 PGN 里每个字节代表什么物理量。
 * 这个库只实现了最常用的几类“身份信息”和“厂商自定义数据”，它们都有统一的三种操作：
 *   Send_Request_xxx     我主动去要（发 REQUEST 0xEA00）
 *   Response_Request_xxx 别人来要，我回复（把结构体里的数据打包发出去）
 *   Read_xxx             收到别人的回复，解析进 from_other_ecu_xxx
 * 看懂其中一个文件，其它几个结构完全一样。
 */

#ifndef SAE_J1939_71_APPLICATION_LAYER_SAE_J1939_71_APPLICATION_LAYER_H_
#define SAE_J1939_71_APPLICATION_LAYER_SAE_J1939_71_APPLICATION_LAYER_H_

/* Enums and structs */
#include "../../Open_SAE_J1939/Structs.h"							/* 数据结构 */
#include "../SAE_J1939_Enums/Enum_Control_Byte.h"					/* ACK/TP 控制字节 */
#include "../SAE_J1939_Enums/Enum_DM1_DM2.h"						/* SPN/FMI */
#include "../SAE_J1939_Enums/Enum_DM14_DM15.h"						/* DM14/DM15 状态码 */
#include "../SAE_J1939_Enums/Enum_Group_Function_Value.h"			/* ACK 组功能值 */
#include "../SAE_J1939_Enums/Enum_NAME.h"							/* NAME 相关常量 */
#include "../SAE_J1939_Enums/Enum_PGN.h"							/* PGN 编号 */
#include "../SAE_J1939_Enums/Enum_Send_Status.h"					/* 发送状态码 */

#ifdef __cplusplus
extern "C" {
#endif

extern void (*Callback_Function_Application)(SAE_Application_Info);	/* 函数指针：用户注册的应用层回调，收到标识类数据时会被调用 */

/* Callback functions */
void SAE_J1939_Set_Application_Callback_Function(void (*Callback_Function_Application_)(SAE_Application_Info));	/* 注册回调；不想用回调可以传 NULL */

/* Software identification */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Software_Identification(J1939 *j1939, uint8_t DA);	/* 向 DA 索取软件标识（PGN 0xFEDA） */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Software_Identification(J1939* j1939, uint8_t DA);	/* 把本机软件标识回复给 DA；超 8 字节自动走 TP */
void SAE_J1939_Read_Response_Request_Software_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析收到的软件标识 */

/* ECU identification */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_ECU_Identification(J1939 *j1939, uint8_t DA);	/* 索取 ECU 标识（0xFDC5）：零件号/序列号/位置/类型 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_ECU_Identification(J1939* j1939, uint8_t DA);	/* 回复 ECU 标识 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Vehicle_Identification(J1939* j1939, uint8_t DA);	/* 回复 VIN 车架号（0xFEEC） */
void SAE_J1939_Read_Response_Request_ECU_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析 ECU 标识 */
void SAE_J1939_Read_Response_Request_Vehicle_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析 VIN */

/* Component identification */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Component_Identification(J1939 *j1939, uint8_t DA);	/* 索取部件标识（0xFEEB） */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Component_Identification(J1939* j1939, uint8_t DA);	/* 回复部件标识 */
void SAE_J1939_Read_Response_Request_Component_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析部件标识 */

/* Proprietary A */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Proprietary_A(J1939* j1939, uint8_t DA);	/* 索取厂商自定义 A 数据（0xEF00） */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Proprietary_A(J1939* j1939, uint8_t DA);	/* 回复自定义 A 数据 */
void SAE_J1939_Read_Response_Request_Proprietary_A(J1939* j1939, uint8_t SA, uint8_t data[]);	/* 解析自定义 A 数据 */

/* Proprietary B */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Proprietary_B(J1939* j1939, uint8_t DA, uint32_t PGN);	/* 索取某个具体的自定义 B PGN（0xFF00~0xFFFF） */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Proprietary_B(J1939* j1939, uint8_t DA, uint32_t PGN, bool * is_supported);	/* 回复 B 类数据；is_supported 告诉调用者本机是否配置了这个 PGN */
void SAE_J1939_Read_Response_Request_Proprietary_B(J1939* j1939, uint8_t SA, uint32_t PGN, uint8_t data[]);	/* 解析 B 类数据，按 PGN 存到对应槽位 */
struct Proprietary_B * Get_Proprietary_B_By_PGN(struct Proprietary * proprietary, uint32_t PGN);	/* 工具函数：在 B 类数组里按 PGN 找对应项，找不到返回 NULL */

#ifdef __cplusplus
}
#endif

#endif /* SAE_J1939_71_APPLICATION_LAYER_SAE_J1939_71_APPLICATION_LAYER_H_ */