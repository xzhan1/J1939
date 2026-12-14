/*
 * General_Purpose_Valve_Estimated_Flow.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【通用阀预计流量，PGN 0xC600】通用阀的流量反馈，比辅助阀多两路 16 位“扩展流量”，
 * 正好把 8 个字节用满（没有保留字节了）。
 *
 * 数据布局：
 *   data[0]    伸出方向标准流量
 *   data[1]    缩回方向标准流量
 *   data[2]    bit7-6 失效安全模式；bit5-4 预留(11)；bit3-0 阀状态
 *   data[3]    bit7-5 限制码
 *   data[4~5]  伸出方向扩展流量（16 位，小端）
 *   data[6~7]  缩回方向扩展流量（16 位，小端）
 */

#include "Application_Layer.h"											/* ISO 11783-7 应用层头文件 */

/* Layers */
#include "../../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"	/* 请求发送 */
#include "../../Hardware/Hardware.h"										/* 硬件层 */

/*
 * Request general purpose valve estimated flow to an ECU
 * PGN: 0x00C600 (50688)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_GENERAL_PURPOSE_VALVE_ESTIMATED_FLOW);	/* 通用阀 PGN 固定，不需要加阀号 */
}

/*
 * Response the request general purpose valve estimated flow to an ECU
 * PGN: 0x00C600 (50688)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA) {
	uint32_t ID = (0x0CC6 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x0C=优先级 3；0xC6=PF(PGN 0xC600)；DA 放 PS；末字节源地址 */
	uint8_t data[8];													/* 8 字节数据场 */
	data[0] = j1939->this_general_purpose_valve_estimated_flow.extend_estimated_flow_standard;		/* 伸出标准流量 */
	data[1] = j1939->this_general_purpose_valve_estimated_flow.retract_estimated_flow_standard;		/* 缩回标准流量 */
	data[2] = (j1939->this_general_purpose_valve_estimated_flow.fail_safe_mode << 6) | (0b11 << 4) | j1939->this_general_purpose_valve_estimated_flow.valve_state; 	/* Bit 5 and 6 are reserved for further use */	/* 失效安全 + 预留 + 阀状态 */
	data[3] = j1939->this_general_purpose_valve_estimated_flow.limit << 5;							/* 限制码放高 3 位 */
	data[4] = j1939->this_general_purpose_valve_estimated_flow.extend_estimated_flow_extended;		/* 伸出扩展流量低字节 */
	data[5] = j1939->this_general_purpose_valve_estimated_flow.extend_estimated_flow_extended >> 8;	/* 伸出扩展流量高字节 */
	data[6] = j1939->this_general_purpose_valve_estimated_flow.retract_estimated_flow_extended;		/* 缩回扩展流量低字节 */
	data[7] = j1939->this_general_purpose_valve_estimated_flow.retract_estimated_flow_extended >> 8;	/* 缩回扩展流量高字节 */
	return CAN_Send_Message(ID, data);									/* 发出，8 字节刚好用完 */
}

/*
 * Read a response request general purpose valve estimated flow from an ECU
 * PGN: 0x00C600 (50688)
 */
void ISO_11783_Read_Response_Request_General_Purpose_Valve_Estimated_Flow(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.extend_estimated_flow_standard = data[0];			/* 伸出标准流量 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.retract_estimated_flow_standard = data[1];		/* 缩回标准流量 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.fail_safe_mode = data[2] >> 6;					/* 高 2 位 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.valve_state = data[2] & 0b00001111;				/* 低 4 位 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.limit = data[3] >> 5;							/* 限制码 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.extend_estimated_flow_extended = (data[5] << 8) | data[4];	/* 小端拼 16 位 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.retract_estimated_flow_extended = (data[7] << 8) | data[6];	/* 小端拼 16 位 */
	j1939->from_other_ecu_general_purpose_valve_estimated_flow.from_ecu_address = SA;							/* 记录来源地址 */
}