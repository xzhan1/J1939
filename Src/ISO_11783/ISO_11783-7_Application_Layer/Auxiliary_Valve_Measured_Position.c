/*
 * Auxiliary_Valve_Measured_Position.c
 *
 *  Created on: 16 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【辅助阀实测位置，PGN 0xFF20 ~ 0xFF2F】阀芯实际跑到哪里了（闭环控制靠它）。
 * 与“预计流量”不同，这里给的是位置：可以是百分比，也可以是微米级绝对位置。
 *
 * 数据布局：
 *   data[0~1]  位置百分比（16 位，小端）
 *   data[2]    bit7-4 预留(全 1)；bit3-0 阀状态
 *   data[3~4]  微米位置（16 位，小端）
 *   data[5~7]  保留
 */

#include "Application_Layer.h"											/* ISO 11783-7 应用层头文件 */

/* 各层头文件 */
#include "../../SAE_J1939/SAE_J1939-21_Transport_Layer/Transport_Layer.h"	/* 请求发送 */
#include "../../Hardware/Hardware.h"										/* 硬件层 */

/* * 向所有 ECU 请求辅助阀实测位置 * PGN: 0x00FF20 (65312) ~ 0x00FF2F (65327) */
ENUM_J1939_STATUS_CODES ISO_11783_Send_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t DA, uint8_t valve_number) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_AUXILIARY_VALVE_MEASURED_POSITION_0 + valve_number); 	/* 0 号阀 PGN + 阀号 */
}

/* * 应答辅助阀实测位置的请求 * PGN: 0x00FF20 (65312) ~ 0x00FF2F (65327) */
ENUM_J1939_STATUS_CODES ISO_11783_Response_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t valve_number) {
	uint32_t ID = (0x0CFF << 16) | ((0x20 + valve_number) << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x0C=优先级 3；0xFF=PF（注意这组是 PF=0xFF，PS 是 0x20+阀号）；末字节源地址 */
	uint8_t data[8];													/* 8 字节数据场 */
	data[0] = j1939->this_auxiliary_valve_measured_position[valve_number].measured_position_percent;			/* 百分比低字节 */
	data[1] = j1939->this_auxiliary_valve_measured_position[valve_number].measured_position_percent >> 8;		/* 百分比高字节（小端） */
	data[2] = 0b11110000 | j1939->this_auxiliary_valve_measured_position[valve_number].valve_state;			/* 高 4 位固定 1（预留），低 4 位阀状态 */
	data[3] = j1939->this_auxiliary_valve_measured_position[valve_number].measured_position_micrometer;			/* 微米位置低字节 */
	data[4] = j1939->this_auxiliary_valve_measured_position[valve_number].measured_position_micrometer >> 8;	/* 微米位置高字节 */
	data[5] = data[6] = data[7] = 0xFF;									/* 剩余 3 字节保留 */
	return CAN_Send_Message(ID, data);									/* 发出 */
}

/* * 读取任意 ECU 对辅助阀实测位置请求的应答——也就是广播报文 * PGN: 0x00FF20 (65312) ~ 0x00FF2F (65327) */
void ISO_11783_Read_Response_Request_Auxiliary_Valve_Measured_Position(J1939 *j1939, uint8_t SA, uint8_t valve_number, uint8_t data[]) {
	j1939->from_other_ecu_auxiliary_valve_measured_position[valve_number].measured_position_percent = (data[1] << 8) | data[0];			/* 小端拼 16 位百分比 */
	j1939->from_other_ecu_auxiliary_valve_measured_position[valve_number].valve_state = 0b00001111 & data[2];							/* 只取低 4 位 */
	j1939->from_other_ecu_auxiliary_valve_measured_position[valve_number].measured_position_micrometer = (data[4] << 8) | data[3];			/* 小端拼 16 位微米位置 */
	j1939->from_other_ecu_auxiliary_valve_measured_position[valve_number].from_ecu_address = SA;											/* 记录来源地址 */
}