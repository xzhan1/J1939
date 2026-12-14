/*
 * Address_Not_Claimed.c
 *
 *  Created on: 19 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【地址不能声明，PGN 0xEE00 + 源地址 254】地址冲突时的“失败通报”：
 * 抢不到地址的 ECU 用 254（空地址 NULL_ADDRESS）当源地址，把 NAME 广播出去，
 * 全网看到源地址是 254 就知道“有台 ECU 没拿到地址”，需要人处理（换地址或排查重名）。
 * 注意：报文头 ID 固定 0x18EEFFFE，低 8 位 0xFE=254 就是关键标志。
 */

#include "Network_Management_Layer.h"								/* 网络管理层头文件 */

/* Layers */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Send Address Not Claimed if the address conflicts with each other
 * PGN: 0x00EE00 (60928)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Address_Not_Claimed(J1939 *j1939) {
	uint32_t ID = 0x18EEFFFE;										/* 优先级 6 + PF 0xEE + 广播 0xFF + 源地址 254（空地址，表示“我没有地址”） */
	uint8_t data[8];												/* 8 字节 NAME，格式与正常地址声明完全一样 */
	data[0] = j1939->information_this_ECU.this_name.identity_number;											/* 编号低 8 位 */
	data[1] = j1939->information_this_ECU.this_name.identity_number >> 8;										/* 编号中 8 位 */
	data[2] = (j1939->information_this_ECU.this_name.identity_number >> 16) |  (j1939->information_this_ECU.this_name.manufacturer_code << 5);	/* 编号高 5 位 + 制造商代码低 3 位 */
	data[3] = j1939->information_this_ECU.this_name.manufacturer_code >> 3;									/* 制造商代码高 8 位 */
	data[4] = (j1939->information_this_ECU.this_name.function_instance << 3) | j1939->information_this_ECU.this_name.ECU_instance;	/* 功能实例 + ECU 实例 */
	data[5] = j1939->information_this_ECU.this_name.function;												/* 功能码 */
	data[6] = j1939->information_this_ECU.this_name.vehicle_system << 1;										/* 车辆系统 */
	data[7] = (j1939->information_this_ECU.this_name.arbitrary_address_capable << 7) | (j1939->information_this_ECU.this_name.industry_group << 4) | j1939->information_this_ECU.this_name.vehicle_system_instance;	/* 可改地址标志 + 行业组 + 系统实例 */
	return CAN_Send_Message(ID, data);								/* 广播出去，让全网知道"我落榜了" */
}

/*
 * Store the address not claimed information about other ECU. In this case, SA will always be 0xFE = 254
 * PGN: 0x00EE00 (60928)
 */
void SAE_J1939_Read_Address_Not_Claimed(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_name.identity_number = ((data[2] & 0b00011111) << 16) | (data[1] << 8) | data[0];	/* 还原 21 位编号 */
	j1939->from_other_ecu_name.manufacturer_code = (data[3] << 3) | (data[2] >> 5);						/* 还原 11 位制造商代码 */
	j1939->from_other_ecu_name.function_instance = data[4] >> 3;										/* 功能实例 */
	j1939->from_other_ecu_name.ECU_instance = data[4] & 0b00000111;										/* ECU 实例 */
	j1939->from_other_ecu_name.function = data[5];														/* 功能码 */
	j1939->from_other_ecu_name.vehicle_system = data[6] >> 1;											/* 车辆系统 */
	j1939->from_other_ecu_name.arbitrary_address_capable = data[7] >> 7;								/* 能否改地址 */
	j1939->from_other_ecu_name.industry_group = (data[7] >> 4) & 0b0111;								/* 行业组 */
	j1939->from_other_ecu_name.vehicle_system_instance = data[7] & 0b00001111;							/* 系统实例 */
	j1939->from_other_ecu_name.from_ecu_address = SA;													/* 来源地址（按约定这里是 254） */
	j1939->number_of_cannot_claim_address++;															/* 失败计数 +1，上层可以据此报警“网络地址冲突” */
}