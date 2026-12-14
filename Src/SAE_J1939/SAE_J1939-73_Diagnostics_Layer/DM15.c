/*
 * DM15.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM15 内存访问应答，PGN 0xD800】对 DM14 的正式回执，格式与 DM14 几乎对称：
 *   data[0]    允许读/写的字节数（低 8 位）
 *   data[1]    bit7-5 字节数高 3 位；bit4 预留填 1；bit3-1 状态；bit0 固定 1
 *   data[2~4]  EDC 参数（被操作地址），小端
 *   data[5]    EDC 扩展
 *   data[6~7]  密钥/种子，小端
 * status 的语义见 Enum_DM14_DM15.h：0=允许继续 1=忙 2=拒绝 3=需要密钥 4=操作完成…
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 报文发送接口 */
#include "../../Hardware/Hardware.h"								/* 硬件层 */

/*
 * Send a memory response. This will be sent after a DM14 memory request
 * PGN: 0x00D800 (55296)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Response_DM15(J1939 *j1939, uint8_t DA, uint16_t number_of_allowed_bytes, uint8_t status, uint32_t EDC_parameter, uint8_t EDCP_extention, uint16_t seed) {
	uint32_t ID = (0x18D8 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x18=优先级 6，0xD8=PF(DM15)；DA 放 PS；末字节源地址 */
	uint8_t response_data[8];									/* DM15 固定 8 字节 */
	response_data[0] = number_of_allowed_bytes;					/* 允许的字节数低 8 位 */
	response_data[1] = ((number_of_allowed_bytes >> 3)&0xE0)   | (0b1 << 4) | (status << 1) | 0b1;	 /* bit 5 and 1 are reserved */	/* 高 3 位字节数 + bit4 预留1 + 状态(bit3-1) + bit0 固定 1 */
	response_data[2] = EDC_parameter;							/* 地址低字节 */
	response_data[3] = EDC_parameter >> 8;						/* 地址中字节 */
	response_data[4] = EDC_parameter >> 16;						/* 地址高字节 */
	response_data[5] = EDCP_extention;							/* 指针扩展原样回显 */
	response_data[6] = seed;									/* 密钥/种子低字节 */
	response_data[7] = seed >> 8;								/* 密钥/种子高字节 */
	return CAN_Send_Message(ID, response_data);					/* 发出 DM15 */
}

/*
 * Store the DM15 information about other ECU (This is actually the response after DM14 request according to J1939 standard)
 * PGN: 0x00D800 (55296)
 */
void SAE_J1939_Read_Response_DM15(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_dm.dm15.number_of_allowed_bytes = ((data[1] & 0b11100000) << 3) | data[0];	/* 拼 16 位字节数 */
	j1939->from_other_ecu_dm.dm15.status = (data[1] >> 1) & 0b0000111;									/* 取 bit3-1 的状态码 */
	j1939->from_other_ecu_dm.dm15.EDC_parameter = (data[4] << 16) | (data[3] << 8) | data[2];			/* 拼 24 位地址 */
	j1939->from_other_ecu_dm.dm15.EDCP_extention = data[5];												/* 指针扩展 */
	j1939->from_other_ecu_dm.dm15.seed = (data[7] << 8) | data[6];										/* 拼 16 位密钥/种子 */
	j1939->from_other_ecu_dm.dm15.from_ecu_address = SA;												/* 记录来源地址 */
}