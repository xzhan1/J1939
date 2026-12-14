/*
 * Auxiliary_Valve_Command.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【辅助阀指令，PGN 0xFE30 ~ 0xFE3F】告诉某个阀“伸出/缩回/回中位，流量开多大”。
 * 一个阀组 16 个阀 → 16 个连续 PGN，阀号直接体现在 PGN 的最后一个字节：
 *   0xFE30 = 0 号阀，0xFE31 = 1 号阀 … 0xFE3F = 15 号阀
 * 所以组 ID 就是 0xFE，PS 字节 = 0x30 + 阀号，看报文 ID 就知道是哪个阀。
 *
 * 数据布局：
 *   data[0]    标准流量指令
 *   data[1]    保留
 *   data[2]    bit7-6 失效安全模式；bit5-4 预留(填 11)；bit3-0 阀状态
 *   data[3~7]  保留
 */

#include "Application_Layer.h"											/* ISO 11783-7 应用层头文件 */

/* Layers */
#include "../../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"	/* 报文发送接口 */
#include "../../Hardware/Hardware.h"										/* 硬件层 */

/*
 * Send an auxiliary valve command to all ECU
 * PGN: 0x00FE30 (65072) to 0x00FE3F (65087)
 */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Auxiliary_Valve_Command(J1939 *j1939, uint8_t valve_number, uint8_t standard_flow, uint8_t fail_safe_mode, uint8_t valve_state) {
	uint32_t ID = (0x0CFE << 16) | ((0x30 + valve_number) << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x0C=优先级 3（控制指令要高优先级）；0xFE=组 ID；0x30+阀号=PS；末字节源地址 */
	uint8_t data[8];													/* 8 字节数据场 */
	data[0] = standard_flow;											/* 第 1 字节：流量指令 */
	data[1] = 0xFF; 												/* Reserved */	/* 保留字节 */
	data[2] = (fail_safe_mode << 6) | (0b11 << 4) | valve_state; 	/* Bit 5 and 6 are reserved */	/* 高 2 位失效安全模式 + 中间 2 位固定 1 + 低 4 位阀状态 */
	data[3] = data[4] = data[5] = data[6] = data[7] = 0xFF;			/* All reserved */	/* 剩余 5 字节保留，链式赋值一次写完 */
	return CAN_Send_Message(ID, data);									/* 广播发出 */
}

/*
 * Read an auxiliary valve command from any ECU - Broadcast in other words
 * PGN: 0x00FE30 (65072) to 0x00FE3F (65087)
 */
void ISO_11783_Read_Auxiliary_Valve_Command(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]) {
	j1939->from_other_ecu_auxiliary_valve_command[valve_number].standard_flow = data[0];				/* 流量指令 */
	j1939->from_other_ecu_auxiliary_valve_command[valve_number].fail_safe_mode = data[2] >> 6;			/* 右移 6 位取高 2 位：失效安全模式 */
	j1939->from_other_ecu_auxiliary_valve_command[valve_number].valve_state = data[2] & 0b00001111;		/* 与 0x0F 相与取低 4 位：阀状态 */
	j1939->from_other_ecu_auxiliary_valve_command[valve_number].from_ecu_address = SA;					/* 记录是谁下的指令 */
}