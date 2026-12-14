/*
 * Address_Claimed.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【地址声明，PGN 0xEE00】J1939 网络的“报到”流程，每个 ECU 上电必须做：
 *   1) 向 0xFF 广播自己的 NAME（8 字节）+ 源地址 → 相当于“我叫 XXX，我占用 0xA2”；
 *   2) 其它 ECU 收到后记录下来（更新地址表）；
 *   3) 如果发现有人和自己的地址一样，就要比 NAME：数值小的保留地址，大的换地址。
 *   4) 想主动发现网络上有谁，就发一帧 REQUEST(0xEA00) 请求 0xEE00，全网都会重报一遍。
 *
 * NAME 的 8 个字节就是 64 位“身份证”，位域划分见 Structs.h 里的 struct Name，
 * 打包/解包时必须严格按位拼接。
 */

#include "Network_Management_Layer.h"								/* 网络管理层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 发 REQUEST 要用 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Send request address claimed to other ECU. Every time we asking addresses from other ECU, then we clear our storage of other ECU
 * PGN: 0x00EE00 (60928)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Address_Claimed(J1939 *j1939, uint8_t DA) {
	/* Delete all addresses by setting them to broadcast address and set the counters to 0 */
	memset(j1939->other_ECU_address, 0xFF, 0xFF);					/* 255 个槽位全部填 0xFF（空），准备重新收集 */
	j1939->number_of_cannot_claim_address = 0;						/* 声明失败计数清零 */
	j1939->number_of_other_ECU = 0;									/* 已知 ECU 个数清零 */
	return SAE_J1939_Send_Request(j1939, DA, PGN_ADDRESS_CLAIMED);	/* 发请求：请把你们的 NAME 报一遍（DA=0xFF 就是全网） */
}

/*
 * Response the request address claimed about this ECU to all ECU - Broadcast. This function must be called at the ECU start up according to J1939 standard
 * PGN: 0x00EE00 (60928)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Address_Claimed(J1939 *j1939) {
	uint32_t ID = (0x18EEFF << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x18=优先级 6，0xEE=PF，0xFF=广播目标，末字节本机源地址 */
	uint8_t data[8];												/* 8 字节 NAME */
	data[0] = j1939->information_this_ECU.this_name.identity_number;											/* NAME bit0-7：编号低 8 位 */
	data[1] = j1939->information_this_ECU.this_name.identity_number >> 8;										/* NAME bit8-15：编号中 8 位 */
	data[2] = (j1939->information_this_ECU.this_name.identity_number >> 16) |  (j1939->information_this_ECU.this_name.manufacturer_code << 5);	/* 低 5 位是编号高 5 位，高 3 位装制造商代码低 3 位 */
	data[3] = j1939->information_this_ECU.this_name.manufacturer_code >> 3;									/* 制造商代码剩下的 8 位 */
	data[4] = (j1939->information_this_ECU.this_name.function_instance << 3) | j1939->information_this_ECU.this_name.ECU_instance;	/* 高 5 位功能实例，低 3 位 ECU 实例 */
	data[5] = j1939->information_this_ECU.this_name.function;												/* 8 位功能码 */
	data[6] = j1939->information_this_ECU.this_name.vehicle_system << 1;										/* 7 位车辆系统，最低位留空(保留) */
	data[7] = (j1939->information_this_ECU.this_name.arbitrary_address_capable << 7) | (j1939->information_this_ECU.this_name.industry_group << 4) | j1939->information_this_ECU.this_name.vehicle_system_instance;	/* 最高位可改地址标志，中间 3 位行业组，低 4 位系统实例 */
	return CAN_Send_Message(ID, data);								/* 广播出去 */
}

/*
 * Store the address claimed information about other ECU
 * PGN: 0x00EE00 (60928)
 */
void SAE_J1939_Read_Response_Request_Address_Claimed(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	/* Check if it's the same address */
	if(j1939->information_this_ECU.this_ECU_address == SA){			/* 有人用了和我一样的地址 → 地址冲突 */
		SAE_J1939_Send_Address_Not_Claimed(j1939);					/* 先报告“我声明不了”，严格实现应再比较 NAME 决定谁让路 */
	}

	/* If not, then store the temporary information */
	j1939->from_other_ecu_name.identity_number = ((data[2] & 0b00011111) << 16) | (data[1] << 8) | data[0];	/* 还原 21 位编号：字节 2 的低 5 位是高位 */
	j1939->from_other_ecu_name.manufacturer_code = (data[3] << 3) | (data[2] >> 5);						/* 还原 11 位制造商代码 */
	j1939->from_other_ecu_name.function_instance = data[4] >> 3;										/* 取高 5 位 */
	j1939->from_other_ecu_name.ECU_instance = data[4] & 0b00000111;										/* 取低 3 位 */
	j1939->from_other_ecu_name.function = data[5];														/* 整个字节 */
	j1939->from_other_ecu_name.vehicle_system = data[6] >> 1;											/* 右移丢掉保留位 */
	j1939->from_other_ecu_name.arbitrary_address_capable = data[7] >> 7;								/* 最高位 */
	j1939->from_other_ecu_name.industry_group = (data[7] >> 4) & 0b0111;								/* 中间 3 位 */
	j1939->from_other_ecu_name.vehicle_system_instance = data[7] & 0b00001111;							/* 低 4 位 */
	j1939->from_other_ecu_name.from_ecu_address = SA;													/* 这份 NAME 属于哪个源地址 */
	/* Remember the source address of the ECU */
	bool exist = false;												/* 先假设这个地址没见过 */
	uint8_t i;
	for (i = 0; i < j1939->number_of_other_ECU; i++){				/* 在已知地址表里查一遍 */
		if (j1939->other_ECU_address[i] == SA){
			exist = true;											/* 已经记过了，不用重复添加 */
		}
	}
	if (!exist){
		j1939->other_ECU_address[j1939->number_of_other_ECU++] = SA;	/* For every new ECU address, count how many ECU */	/* 新地址追加到表尾，并让计数 +1 */
	}
}