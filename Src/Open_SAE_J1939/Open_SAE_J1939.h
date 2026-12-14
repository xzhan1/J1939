/*
 * Open_SAE_J1939.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【总入口头文件】应用层只需要 #include 这一个头文件，就能用到下面所有层的函数。
 * 这里是“对外 API”的收口处：三个函数 + 一个“这次收到的是什么”的枚举。
 */

#ifndef OPEN_SAE_J1939_OPEN_SAE_J1939_H_
#define OPEN_SAE_J1939_OPEN_SAE_J1939_H_

/* Enum and structs */
#include "Structs.h"										/* 数据结构与全局宏，所有层都依赖它，必须最先包含 */

/* Layers */
#include "../SAE_J1939/SAE_J1939-71_Application_Layer/Application_Layer.h"		/* 应用层：标识符读写、VIN 等业务数据 */
#include "../SAE_J1939/SAE_J1939-73_Diagnostics_Layer/Diagnostics_Layer.h"		/* 诊断层：DM1/DM2/DM3/DM14/DM15/DM16 故障码与内存访问 */
#include "../SAE_J1939/SAE_J1939-81_Network_Management_Layer/Network_Management_Layer.h"	/* 网络管理层：地址声明、地址冲突、命令式改地址 */
#include "../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"			/* 传输层：REQUEST/ACK 与多帧传输 TP（最长 1785 字节） */

#ifdef __cplusplus
extern "C" {											/* 用 C++ 编译时按 C 的符号规则链接，避免名字改编（name mangling） */
#endif


/* Enum for the supported functionality */
typedef enum {											/* Listen_For_Messages 的返回值：告诉上层“这一帧被我归到哪一类了”，方便做分发 */
	RX_MSG_NONE = 0,									/* 没有新报文（缓冲里没有东西可处理） */
    RX_MSG_ACK,											/* 收到应答 ACK（0xE800） */
    RX_MSG_REQ,											/* 收到请求 REQUEST（0xEA00） */
    RX_MSG_REQ_DM14,									/* 收到 DM14 内存读写请求（0xC900） */
    RX_MSG_DM15,										/* 收到 DM15 内存读写应答（0xD800） */
    RX_MSG_DM16,										/* 收到 DM16 二进制数据块（0xD700） */
    RX_MSG_TP_CONN_MANAGEMENT,							/* 收到 TP.CM 连接管理帧（0xEC00） */
    RX_MSG_TP_CONN_DATA_TRANSFER,						/* 收到 TP.DT 数据传送帧（0xEB00） */
    RX_MSG_RESP_REQ_PROPRIETARY_A,						/* 收到别人应答的厂商自定义 A 数据 */
    RX_MSG_RESP_REQ_PROPRIETARY_B,						/* 收到别人应答的厂商自定义 B 数据 */
    RX_MSG_RESP_REQ_ADDR_CLAIMED,						/* 收到别人应答的 NAME（地址已声明） */
    RX_MSG_ADDR_NOT_CLAIMED,							/* 收到“地址不能被声明”（0xEE00 带回 254 空地址） */
    RX_MSG_RESP_REQ_DM1,								/* 收到别人应答的 DM1 */
    RX_MSG_RESP_REQ_DM2,								/* 收到别人应答的 DM2 */
    RX_MSG_RESP_REQ_SOFTWARE_IDENTIFICATION,			/* 收到别人应答的软件标识 */
    RX_MSG_RESP_REQ_ECU_IDENTIFICATION,					/* 收到别人应答的 ECU 标识 */
    RX_MSG_RESP_REQ_COMPONENT_IDENTIFICATION,			/* 收到别人应答的部件标识 */
    RX_MSG_RESP_REQ_AUX_ESTIMATED_FLOW,					/* 收到辅助阀预计流量（ISO 11783-7） */
    RX_MSG_RESP_REQ_GP_VALVE_ESTIMATED_FLOW,			/* 收到通用阀预计流量 */
    RX_MSG_RESP_REQ_AUX_VALVE_MEASURED_POSITION,		/* 收到辅助阀实测位置 */
    RX_MSG_AUX_VALVE_CMD,								/* 收到辅助阀指令 */
    RX_MSG_GP_VALVE_CMD,								/* 收到通用阀指令 */
	RX_MSG_VEHICLE_IDENTIFICATION,						/* 收到 VIN 车架号 */
    RX_MSG_NOT_SUPPORTED,								/* 这是个合法 J1939 报文，但本库没实现处理逻辑 */
    RX_MSG_NOT_SAE_J1939,								/* 根本不是 J1939（比如标准帧/11 位 ID 的私有报文） */
    RX_MSG_UNKNOWN										 /* 认不出来，来源未知 */
} ENUM_J1939_RX_MSG;

/* This functions must be called all the time, or be placed inside an interrupt listener */
ENUM_J1939_RX_MSG Open_SAE_J1939_Listen_For_Messages(J1939 *j1939);	/* 主循环里反复调用，或 CAN 接收中断里调用：从硬件取一帧，解析并分发到对应层 */

/* This function should ONLY be called at your ECU startup */
bool Open_SAE_J1939_Startup_ECU(J1939* j1939);			/* 上电时调用一次：装填 NAME、申请地址、把本机信息从存储里读回来 */

/* This function should ONLY be called at your ECU closedown */
bool Open_SAE_J1939_Closedown_ECU(J1939* j1939);		/* 下电前调用一次：把本机信息写进存储，避免下次上电重新声明地址 */

#ifdef __cplusplus
}
#endif

#endif /* OPEN_SAE_J1939_OPEN_SAE_J1939_H_ */