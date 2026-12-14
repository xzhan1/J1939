/*
 * DM16.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM16 二进制数据块，PGN 0xD700】DM14/DM15 握手成功后，真正搬数据用的报文。
 * 数据布局：data[0] = 数据字节数 N，后面跟 N 字节原始数据。
 *   N ≤ 7 → 单帧（1+N ≤ 8）
 *   N > 7 → 走 TP 多帧（DM16 一次最多 255 字节）
 * 读取内存时方向相反：ECU 用 DM16 把数据发给你；写入时是你用 DM16 把数据发给 ECU。
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/* 
 * Send binary data transfer. This will be sent after DM15 memory response (if DM15 was proceeded)
 * PGN: 0x00D700 (55040)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Binary_Data_Transfer_DM16(J1939 *j1939, uint8_t DA, uint8_t number_of_occurences, uint8_t raw_binary_data[]) {
	if(number_of_occurences < 8) {									/* 数据 ≤ 7 字节，单帧能装下（1 字节长度 + 最多 7 字节数据） */
		uint32_t ID = (0x18D7 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x18=优先级 6，0xD7=PF(DM16) */
		uint8_t data[7 + 1];												/* number_of_occurences must be 7 */
		data[0] = number_of_occurences;										/* How much binary data we want to send */	/* 第 1 字节：数据长度 */
		uint8_t i;
		for(i = 0; i < number_of_occurences; i++){
			data[i+1] = raw_binary_data[i];								/* 逐字节搬运数据本体 */
		}
		return CAN_Send_Message(ID, data);							/* 单帧发出 */
	}else{
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 0;	/* 写指针归零 */
		j1939->this_ecu_tp_dt.data[j1939->this_ecu_tp_cm.total_message_size_being_transmitted++] = number_of_occurences;	/* 长度字节也作为消息的第 1 字节一起传 */
		uint8_t i;
		for(i = 0; i < number_of_occurences; i++){
			j1939->this_ecu_tp_dt.data[j1939->this_ecu_tp_cm.total_message_size_being_transmitted++] = raw_binary_data[i];				/* When i = 0, then total_message_size = 1 */	/* 数据紧随长度之后，所以第一个数据的下标是 1 */
		}
		/* Send TP CM */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 1+N 字节 → 包数 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_DM16;	/* 这批包属于 DM16 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
		if(status != STATUS_SEND_OK){
			return status;
		}

		/* Check if we are going to send it directly (BAM) */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* 广播直接连发 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;
	}
}


/*
 * Read binary data transfer
 * PGN: 0x00D700 (55040)
 */
void SAE_J1939_Read_Binary_Data_Transfer_DM16(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_dm.dm16.number_of_occurences = data[0];	/* 第 1 字节：本次数据长度 */
	j1939->from_other_ecu_dm.dm16.from_ecu_address = SA;			/* 记录来源地址 */
	memset(j1939->from_other_ecu_dm.dm16.raw_binary_data, 0, sizeof(j1939->from_other_ecu_dm.dm16.raw_binary_data));	/* 先清空 255 字节缓冲区，避免残留上次数据 */
	uint8_t i;
	for(i = 0; i < data[0]; i++){
		j1939->from_other_ecu_dm.dm16.raw_binary_data[i] = data[i+1];	/* 跳过长度字节，逐字节拷贝 */
	}
}