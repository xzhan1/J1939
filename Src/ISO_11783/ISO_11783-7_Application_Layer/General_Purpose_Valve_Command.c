/*
 * General_Purpose_Valve_Command.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【通用阀指令，PGN 0xC400】整个 ECU 只有一个通用阀，所以 PGN 固定、点对点发送（PF=0xC4 < 240，PS 是目标地址）。
 * 相比辅助阀指令多了一个 16 位“扩展流量”，可以用更高的精度/量程下发开度。
 *
 * 数据布局：
 *   data[0]    标准流量
 *   data[1]    保留
 *   data[2]    bit7-6 失效安全模式；bit5-4 预留(11)；bit3-0 阀状态
 *   data[3~4]  扩展流量（16 位，小端）
 *   data[5~7]  保留
 */

#include "Application_Layer.h"											/* ISO 11783-7 应用层头文件 */

/* Layers */
#include "../../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"	/* 报文发送 */
#include "../../Hardware/Hardware.h"										/* 硬件层 */

/*
 * Send a general purpose valve command to an ECU
 * PGN: 0x00C400 (50176)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Send_General_Purpose_Valve_Command(J1939 *j1939, uint8_t DA, uint8_t standard_flow, uint8_t fail_safe_mode, uint8_t valve_state, uint16_t extended_flow) {
	uint32_t ID = (0x0CC4 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x0C=优先级 3；0xC4=PF（点对点，PGN 0xC400）；DA 放 PS；末字节源地址 */
	uint8_t data[8];													/* 8 字节数据场 */
	data[0] = standard_flow;											/* 标准流量 */
	data[1] = 0xFF; 												 /* Reserved */	/* 保留 */
	data[2] = (fail_safe_mode << 6) | (0b11 << 4) | valve_state; 	 /* Bit 5 and 6 are reserved */	/* 失效安全模式 + 预留 2 位 + 阀状态 */
	data[3] = extended_flow;											/* 扩展流量低字节 */
	data[4] = extended_flow >> 8;										/* 扩展流量高字节（小端） */
	data[5] = data[6] = data[7] = 0xFF;								 /* All reserved */	/* 剩余保留 */
	return CAN_Send_Message(ID, data);									/* 发出 */
}

/*
 * Read a general purpose valve command from an ECU
 * PGN: 0x00C400 (50176)
 */
void ISO_11783_Read_General_Purpose_Valve_Command(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_general_purpose_valve_command.standard_flow = data[0];								/* 标准流量 */
	j1939->from_other_ecu_general_purpose_valve_command.fail_safe_mode = data[2] >> 6;						/* 高 2 位：失效安全模式 */
	j1939->from_other_ecu_general_purpose_valve_command.valve_state = data[2] & 0b00001111;					/* 低 4 位：阀状态 */
	j1939->from_other_ecu_general_purpose_valve_command.extended_flow = (data[4] << 8) | data[3];			/* 小端拼 16 位扩展流量 */
	j1939->from_other_ecu_general_purpose_valve_command.from_ecu_address = SA;								/* 记录谁下的命令 */
}