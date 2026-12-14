/*
 * Auxiliary_Valve_Estimated_Flow.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【辅助阀预计流量，PGN 0xFE10 ~ 0xFE1F】阀反馈给上位机：“我预计能过这么多油”。
 * 注意 PGN 低字节是 0x10 + 阀号，和指令报文（0x30 + 阀号）是两组不同的 PGN，不要混。
 *
 * 数据布局：
 *   data[0]    伸出方向标准流量
 *   data[1]    缩回方向标准流量
 *   data[2]    bit7-6 失效安全模式；bit5-4 预留(11)；bit3-0 阀状态
 *   data[3]    bit7-5 限制码；低位保留
 *   data[4~7]  保留
 */

#include "Application_Layer.h"											/* ISO 11783-7 应用层头文件 */

/* Layers */
#include "../../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"	/* 请求发送 */
#include "../../Hardware/Hardware.h"										/* 硬件层 */

/*
 * Request auxiliary valve estimated flow to all ECU
 * PGN: 0x00FE10 (65040) to 0x00FE1F (65055)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_Auxiliary_Valve_Estimated_Flow(J1939 *j1939, uint8_t DA, uint8_t valve_number) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_0 + valve_number); /* valve_number can be 0 to 15 */	/* 0 号阀的 PGN 加上阀号，就得到目标阀的 PGN */
}

/*
 * Response the request auxiliary valve estimated flow to all ECU
 * PGN: 0x00FE10 (65040) to 0x00FE1F (65055)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_Auxiliary_Valve_Estimated_Flow(J1939 *j1939, uint8_t valve_number) {
	uint32_t ID = (0x0CFE << 16) | ((0x10 + valve_number) << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x0C=优先级 3；0xFE=组 ID；0x10+阀号=PS；末字节源地址 */
	uint8_t data[8];													/* 8 字节数据场 */
	data[0] = j1939->this_auxiliary_valve_estimated_flow[valve_number].extend_estimated_flow_standard;		/* 第 1 字节：伸出方向预计流量 */
	data[1] = j1939->this_auxiliary_valve_estimated_flow[valve_number].retract_estimated_flow_standard;		/* 第 2 字节：缩回方向预计流量 */
	data[2] = (j1939->this_auxiliary_valve_estimated_flow[valve_number].fail_safe_mode << 6) | (0b11 << 4) | j1939->this_auxiliary_valve_estimated_flow[valve_number].valve_state; 	/* Bit 5 and 6 are reserved */	/* 高 2 位失效安全 + 预留 2 位 + 低 4 位阀状态 */
	data[3] = j1939->this_auxiliary_valve_estimated_flow[valve_number].limit << 5;						/* 限制码放高 3 位，其余位为 0 */
	data[4] = data[5] = data[6] = data[7] = 0xFF;					/* All reserved */	/* 剩余 4 字节保留 */
	return CAN_Send_Message(ID, data);									/* 发出 */
}

/*
 * Read a response request auxiliary valve estimated flow from any ECU - Broadcast in other words
 * PGN: 0x00FE10 (65040) to 0x00FE1F (65055)
 */
void ISO_11783_Read_Response_Request_Auxiliary_Estimated_Flow(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]) {
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].extend_estimated_flow_standard = data[0];		/* 伸出方向预计流量 */
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].retract_estimated_flow_standard = data[1];		/* 缩回方向预计流量 */
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].fail_safe_mode = data[2] >> 6;					/* 取高 2 位 */
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].valve_state = data[2] & 0b00001111;				/* 取低 4 位 */
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].limit = data[3] >> 5;							/* 限制码在 bit7-5，右移 5 位取出 */
	j1939->from_other_ecu_auxiliary_valve_estimated_flow[valve_number].from_ecu_address = SA;							/* 记录来源地址 */
}