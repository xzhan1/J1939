/*
 * Commanded_Address.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【命令式地址，PGN 0xFED8】由“诊断仪/上位机”发起的强制改地址：
 * “你这台 ECU，从今天起改用地址 0x81，NAME 也一起改掉”。
 * 数据共 9 字节 = 8 字节 NAME + 1 字节新地址，超过 8 字节，所以必须走 TP 多帧（固定 2 包）。
 *
 * 接收侧要做 4 件事，顺序不能乱：
 *   1) 广播“我的旧地址不要了”（地址删除）
 *   2) 写入新的 NAME 和地址
 *   3) 存进非易失存储（否则断电就丢）
 *   4) 用新地址重新广播一次地址声明
 */

#include "Network_Management_Layer.h"								/* 网络管理层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* TP 多帧 */
#include "../../Hardware/Hardware.h"								/* Save_Struct 与发送接口 */

/*
 * Send commanded address to another ECU
 * PGN: 0x00FED8 (65240)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Commanded_Address(J1939 *j1939, uint8_t DA, uint8_t new_ECU_address, uint32_t identity_number, uint16_t manufacturer_code, uint8_t function_instance, uint8_t ECU_instance, uint8_t function, uint8_t vehicle_system, uint8_t arbitrary_address_capable, uint8_t industry_group, uint8_t vehicle_system_instance) {
	/* Multiple messages - Load data */
	j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = 2;	/* 9 字节 = 2 包（7+2），直接写死比计算更直观 */
	j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 9;	/* 总长度 9 字节 */
	j1939->this_ecu_tp_dt.data[0] = identity_number;											/* NAME 编号低 8 位 */
	j1939->this_ecu_tp_dt.data[1] = identity_number >> 8;										/* 编号中 8 位 */
	j1939->this_ecu_tp_dt.data[2] = (identity_number >> 16) |  (manufacturer_code << 5);			/* 编号高 5 位 + 制造商代码低 3 位 */
	j1939->this_ecu_tp_dt.data[3] = manufacturer_code >> 3;										/* 制造商代码高 8 位 */
	j1939->this_ecu_tp_dt.data[4] = (function_instance << 3) | ECU_instance;					/* 功能实例 + ECU 实例 */
	j1939->this_ecu_tp_dt.data[5] = function;													/* 功能码 */
	j1939->this_ecu_tp_dt.data[6] = vehicle_system << 1;										/* 车辆系统 */
	j1939->this_ecu_tp_dt.data[7] = (arbitrary_address_capable << 7) | (industry_group << 4) | vehicle_system_instance;	/* 可改地址 + 行业组 + 系统实例 */
	j1939->this_ecu_tp_dt.data[8] = new_ECU_address;							/* New address of the ECU we are sending to*/	/* 第 9 字节：新地址，这是整条报文的“目的” */

	/* Send TP CM */
	j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_COMMANDED_ADDRESS;	/* 这批包属于 0xFED8 */
	j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */	/* 广播用 BAM，点对点用 RTS */
	ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
	if(status != STATUS_SEND_OK){
		return status;
	}

	/* Check if we are going to send it directly (BAM) */
	if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* 广播场景直接连发 */
		j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
		return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
	}
	return status;													/* RTS 等对方 CTS */

}

/*
 * Read the commanded address from another ECU. Will always be called from Transport Protocol Data Transfer due to 9 bytes of data
 * PGN: 0x00FED8 (65240)
 */
void SAE_J1939_Read_Commanded_Address(J1939 *j1939, uint8_t data[]) {
	/* Send to all ECU that the current address is unused */
	SAE_J1939_Send_Address_Delete(j1939, 0xFF, j1939->information_this_ECU.this_ECU_address);	/* 第 1 步：广播“我放弃旧地址”，让别人可以复用 */

	/* Apply new NAME and address for this ECU */
	j1939->information_this_ECU.this_name.identity_number = ((data[2] & 0b00011111) << 16) | (data[1] << 8) | data[0];	/* 第 2 步：把 9 字节拆回 NAME 各字段 */
	j1939->information_this_ECU.this_name.manufacturer_code = (data[3] << 3) | (data[2] >> 5);	/* 制造商代码 */
	j1939->information_this_ECU.this_name.function_instance = data[4] >> 3;						/* 功能实例 */
	j1939->information_this_ECU.this_name.ECU_instance = data[4] & 0b00000111;					/* ECU 实例 */
	j1939->information_this_ECU.this_name.function = data[5];									/* 功能码 */
	j1939->information_this_ECU.this_name.vehicle_system = data[6] >> 1;						/* 车辆系统 */
	j1939->information_this_ECU.this_name.arbitrary_address_capable = data[7] >> 7;				/* 是否允许改地址 */
	j1939->information_this_ECU.this_name.industry_group = (data[7] >> 4) & 0b0111;				/* 行业组 */
	j1939->information_this_ECU.this_name.vehicle_system_instance = data[7] & 0b00001111;		/* 系统实例 */
	j1939->information_this_ECU.this_ECU_address = data[8]; 		/* New address of this ECU */	/* 第 9 字节：新地址生效，之后所有报文都用它当源地址 */
	Save_Struct((uint8_t*)&j1939->information_this_ECU, sizeof(Information_this_ECU), INFORMATION_THIS_ECU);	/* 第 3 步：立刻落盘，防止掉电后地址丢失 */

	/* Broadcast the new NAME and address of this ECU */
	SAE_J1939_Response_Request_Address_Claimed(j1939);				/* 第 4 步：用新地址重新广播地址声明，通知全网 */
}