/*
 * DM14.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM14 内存读写请求，PGN 0xD900】这是“诊断里的高级功能”：直接读写 ECU 的 FLASH/EEPROM/RAM。
 * 三者配合使用，构成一次完整的内存访问事务：
 *   DM14（本文件）   客户端 → ECU：我要读/写哪个地址、多少字节，可能需要密钥
 *   DM15（DM15.c）   ECU → 客户端：允许读多少字节 / 需要密钥 / 操作完成 / 操作失败
 *   DM16（DM16.c）   双向搬运二进制数据块（最多 255 字节）
 *
 * 数据布局 8 字节：
 *   data[0]     请求的字节数（低 8 位）
 *   data[1]     bit7-5 字节数高 3 位；bit4 指针类型；bit3-1 命令；bit0 固定 1
 *   data[2~4]   指针（24 位地址），小端
 *   data[5]     指针扩展（配合指针定位更高位地址/存储区）
 *   data[6~7]   密钥（16 位），小端
 *
 * command 的取值见 Enum_DM14_DM15.h：0=读 1=写 2=读并清除 3=发送密钥 …
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 报文发送接口 */
#include "../../Hardware/Hardware.h"								/* FLASH_EEPROM_RAM_Memory 硬件读写实现 */

/*
 * Request DM14 from another ECU
 * PGN: 0x00D900 (55552)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM14(J1939 *j1939, uint8_t DA, uint16_t number_of_requested_bytes, uint8_t pointer_type, uint8_t command, uint32_t pointer, uint8_t pointer_extension, uint16_t key) {
	uint32_t ID = (0x18D9 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x18=优先级 6，0xD9=PF(DM14 点对点)；DA 放 PS */
	uint8_t data[8];											/* DM14 固定 8 字节 */
	data[0] = number_of_requested_bytes;						/* 字节数低 8 位（16 位字段只低 8 位放这里） */
	data[1] = ((number_of_requested_bytes >> 3)&0xE0) | (pointer_type << 4) | (command << 1) | 0b1;	/* 高 3 位字节数(bit7-5) + 指针类型(bit4) + 命令(bit3-1) + 固定 1(bit0) */
	data[2] = pointer;											/* 地址低字节 */
	data[3] = pointer >> 8;										/* 地址中字节 */
	data[4] = pointer >> 16;									/* 地址高字节（总共 24 位地址空间） */
	data[5] = pointer_extension;								/* 指针扩展字节：部分厂家用它区分 FLASH/EEPROM/RAM */
	data[6] = key;												/* 密钥低字节 */
	data[7] = key >> 8;											/* 密钥高字节 */
	return CAN_Send_Message(ID, data);							/* 发出 DM14 */
}

/*
 * Read the request of DM14 memory request to other ECU about this ECU
 * PGN: 0x00D900 (55552)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Read_Request_DM14(J1939 *j1939, uint8_t DA, uint8_t data[]) {
	/* These are information the ECU want to have */
	uint16_t number_of_requested_bytes = ((data[1] & 0b11100000) << 3) | data[0];	/* 拼 16 位字节数：bit7-5 左移 3 位回到 bit10-8，再或上低 8 位 */
	uint8_t pointer_type = (data[1] >> 4) & 0b0001;				/* bit4：指针类型 */
	uint8_t command = (data[1] >> 1) & 0b0000111;				/* bit3-1：命令（读/写/发密钥…） */
	uint32_t pointer = (data[4] << 16) | (data[3] << 8) | data[2];	/* 拼 24 位地址，小端 */
	uint8_t pointer_extension = data[5];						/* 指针扩展 */
	uint16_t key = (data[7] << 8) | data[6];					/* 拼 16 位密钥，小端 */

	/* Load up the amount of bytes we want to send via DM16 */
	uint8_t raw_binary_data[MAX_TP_DT];							/* 中转缓冲：硬件层把读到的数据填进这里 */

	/* Here we ask the flash, eeprom or ram and use pointers */
	FLASH_EEPROM_RAM_Memory(&number_of_requested_bytes, pointer_type, &command, &pointer, &pointer_extension, &key, raw_binary_data);	/* ★ 唯一需要你按实际芯片改的函数：真正去读/写存储，并可能修改 command(状态)、字节数、密钥 */

	/* Prepare a DM15 PGN: 0x00D800 response back to DA */
	uint16_t number_of_allowed_bytes = number_of_requested_bytes;	/* 用硬件层回填的“实际允许字节数” */
	uint8_t status = command;									/* 硬件层会把 command 改写成 DM15 的状态码 */
	uint32_t EDC_parameter = pointer;							/* 回填被操作的地址 */
	uint8_t EDCP_extention = pointer_extension;					/* 回填指针扩展 */
	uint16_t seed = key;										/* 回填密钥/种子 */
	status = SAE_J1939_Send_Response_DM15(j1939, DA, number_of_allowed_bytes, status, EDC_parameter, EDCP_extention, seed);	/* 先回一帧 DM15 报告“能不能做” */

	/* Check if our message was OK - Send DM16 binary data transfer */
	if(status == STATUS_DM15_PROCEED) {							/* DM15 说“可以继续”，那就用 DM16 把数据发过去 */
		if(SAE_J1939_Send_Binary_Data_Transfer_DM16(j1939, DA, number_of_allowed_bytes, raw_binary_data) == STATUS_SEND_OK){	/* 数据块发送成功 */
			status = SAE_J1939_Send_Response_DM15(j1939, DA, number_of_allowed_bytes, STATUS_DM15_OPERATION_COMPLETED, EDC_parameter, EDCP_extention, seed);	/* 再补一帧 DM15：本次操作完成 */
		}else{
			status = SAE_J1939_Send_Response_DM15(j1939, DA, number_of_allowed_bytes, STATUS_DM15_OPERATION_FAILED, EDC_parameter, EDCP_extention, seed);	/* 发送失败，回“操作失败” */
		}
	}
	return status;												/* 返回最后一次 DM15 的发送结果 */

}