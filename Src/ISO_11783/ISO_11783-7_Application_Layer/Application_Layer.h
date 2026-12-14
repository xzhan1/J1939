/*
 * Application_Layer.h
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【ISO 11783-7，农机/工程机械的“液压阀控制”部分】它不是 SAE J1939 标准，而是建立在 J1939 之上的
 * 应用层协议（俗称 ISOBUS）。如果你的项目是农机具、拖拉机、挖掘机的电液控制，就会用到这一层。
 *
 * 两个概念：
 *   辅助阀(auxiliary valve)：一个阀组最多 16 个阀，每个阀有自己的 PGN（PGN 低 4 位 = 阀号）
 *   通用阀(general purpose valve)：整个 ECU 只有一个，用固定 PGN
 *
 * 每种阀都有 3 类报文：指令(Command，我说了算) / 预计流量(Estimated Flow，阀反馈) / 实测位置(Measured Position，传感器反馈)
 * 和 J1939 应用层一样的套路：Send_Request / Response_Request / Read，很规整。
 */

#ifndef ISO_11783_ISO_11783_7_APPLICATION_LAYER_ISO_11783_7_APPLICATION_LAYER_H_
#define ISO_11783_ISO_11783_7_APPLICATION_LAYER_ISO_11783_7_APPLICATION_LAYER_H_

/* Enums and struct */
#include "../../Open_SAE_J1939/Structs.h"							/* 数据结构（阀相关的结构体都在这里） */
#include "../../SAE_J1939/SAE_J1939_Enums/Enum_PGN.h"				/* PGN 编号（阀类 PGN 也在这里） */
#include "../../SAE_J1939/SAE_J1939_Enums/Enum_Send_Status.h"		/* 发送状态码 */
#include "../ISO_11783_Enums/Enum_Valves.h"						/* 阀状态枚举（缩回/伸出/中位…） */

#ifdef __cplusplus
extern "C" {
#endif

/* Auxiliary Valve Command */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Auxiliary_Valve_Command(J1939 *j1939, uint8_t valve_number, uint8_t standard_flow, uint8_t fail_safe_mode, uint8_t valve_state);	/* 命令第 N 个辅助阀按指定流量动作 */
void ISO_11783_Read_Auxiliary_Valve_Command(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]);	/* 收到别人对第 N 个阀的指令 */

/* Auxiliary Valve Estimated Flow */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_Auxiliary_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA, uint8_t valve_number);	/* 索取第 N 个辅助阀的预计流量 */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_Auxiliary_Valve_Estimated_Flow(J1939 *j1939, uint8_t valve_number);	/* 广播本机第 N 个辅助阀的预计流量 */
void ISO_11783_Read_Response_Request_Auxiliary_Estimated_Flow(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]);	/* 解析收到的预计流量 */

/* Auxiliary Valve Measured Position */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t DA, uint8_t valve_number);	/* 索取第 N 个辅助阀的实测位置 */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t valve_number);	/* 广播本机第 N 个辅助阀的实测位置 */
void ISO_11783_Read_Response_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]);	/* 解析收到的实测位置 */

/* General Purpose Valve Command */
ENUM_J1939_STATUS_CODES ISO_11783_Send_General_Purpose_Valve_Command(J1939 *j1939, uint8_t DA, uint8_t standard_flow, uint8_t fail_safe_mode, uint8_t valve_state, uint16_t extended_flow);	/* 命令通用阀动作（比辅助阀多一个 16 位流量） */
void ISO_11783_Read_General_Purpose_Valve_Command(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 收到对通用阀的指令 */

/* General Purpose Valve Estimated Flow */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA);	/* 索取通用阀预计流量 */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA);	/* 回复通用阀预计流量 */
void ISO_11783_Read_Response_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t SA, uint8_t data[]);	/* 解析通用阀预计流量 */

#ifdef __cplusplus
}
#endif

#endif /* ISO_11783_ISO_11783_7_APPLICATION_LAYER_ISO_11783_7_APPLICATION_LAYER_H_ */