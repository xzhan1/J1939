/*
 * Request_Proprietary_B.c
 *
 *  Created on: 3 November 2024
 *      Author: Guillermo Rodríguez
 *
 * 【厂商自定义 B，PGN 0xFF00~0xFFFF】和 A 类的区别有三点，新手最容易踩坑：
 *   1) B 类是“广播式”PGN（PF=0xFF，PS 就是组扩展），一帧可以被全网所有 ECU 收到，没有目标地址；
 *   2) 每个 PGN 的具体含义由厂家自己约定，比如 0xFF10 表示“给我 100 个标定量”；
 *   3) 因为一个 ECU 可能关注很多个 B 类 PGN，所以结构体里是一个数组，
 *      用 MAX_PROPRIETARY_B_PGNS 控制能同时处理几个，用 pgn 字段区分。
 * 本文件额外提供 Get_Proprietary_B_By_PGN()：线性查找对应 PGN 的缓冲区。
 */

#include "Application_Layer.h"										/* 应用层头文件 */

 /* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Request Proprietary B to another ECU
 * PGN: 0x00FF00 <-> 0x00FFFF
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Proprietary_B(J1939* j1939, uint8_t DA, uint32_t PGN) {
	return SAE_J1939_Send_Request(j1939, DA, PGN);					/* 和 A 类不同：这里要指定具体是哪个 B 类 PGN */
}

 // IMPORTANT: This function can return NULL if given PGN is not expected in this ECU
struct Proprietary_B * Get_Proprietary_B_By_PGN(struct Proprietary * proprietary, uint32_t PGN)
{
	for (int i = 0; i < MAX_PROPRIETARY_B_PGNS; ++i)				/* 在配置的槽位里逐个比对 */
	{
		if (proprietary->proprietary_B[i].pgn == PGN)				/* 找到 pgn 字段相等的那个槽 */
		{
			return &proprietary->proprietary_B[i];					/* 返回它的地址，调用者可以直接读写里面的 data */
		}
	}
	return NULL;													/* 没配置这个 PGN：调用者必须判空，否则会空指针崩溃 */
}

/*
 * Response the request Proprietary B about this ECU
 * PGN: 0x00FF00 <-> 0x00FFFF
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Proprietary_B(J1939* j1939, uint8_t DA, uint32_t PGN, bool * is_supported) {
	struct Proprietary_B * proprietary_B = Get_Proprietary_B_By_PGN(&j1939->this_proprietary, PGN);	/* 先确认本机是否准备了这组数据 */
	if (proprietary_B == NULL) /* This PGN is not implemented on this ECU, can't send reply */
	{
		*is_supported = false;										/* 告诉调用者“我没有”，调用者会回 ACK:不支持 */
		return STATUS_SEND_ERROR;									/* 没有数据可发，返回错误码 */
	}
	*is_supported = true;											/* 有这组数据，继续往下发 */

	/* Find the length of the array fields */
	uint16_t length_of_each_field = proprietary_B->total_bytes;		/* 这组数据的长度 */
	if (length_of_each_field < 9) {									/* ≤ 8 字节，单帧发送 */
		/* If each field have the length 8 or less, then we can send Proprietary B as it was a normal message */
		uint32_t ID = (PGN << 8) | j1939->information_this_ECU.this_ECU_address;	/* B 类 PGN 直接就是 ID 主体：PGN 左移 8 位再拼源地址，没有目标地址概念 */
		uint8_t data[8];
		memcpy(data, proprietary_B->data, length_of_each_field);	/* 拷数据 */
		return CAN_Send_Message(ID, data);							/* 发出去 */
	}
	else {
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = length_of_each_field;	/* 大数据走 TP */
		memcpy(j1939->this_ecu_tp_dt.data, proprietary_B->data, length_of_each_field);	/* 搬进 TP 缓冲区 */
		
		/* Send TP CM */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 算包数 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN;	/* 注意：这里填的是具体的 B 类 PGN，不是 0xFF00 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);
		if (status != STATUS_SEND_OK) {
			return status;
		}

		/* Check if we are going to send it directly (BAM) */
		if (j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM) {
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;
	}
}

/*
 * Store the Proprietary B about other ECU
 * PGN: 0x00FF00 <-> 0x00FFFF
 */
void SAE_J1939_Read_Response_Request_Proprietary_B(J1939* j1939, uint8_t SA, uint32_t PGN, uint8_t data[]) {
	struct Proprietary_B * proprietary_B = Get_Proprietary_B_By_PGN(&j1939->from_other_ecu_proprietary, PGN);	/* 找回这个 PGN 对应的接收槽 */

	if (proprietary_B == NULL) /* Proprietary B is not expected, don't fill the data anywhere */
	{
		return;														/* 本机不关心这个 PGN，直接丢弃，不报错 */
	}

	uint16_t total_bytes = proprietary_B->total_bytes;				/* 期望长度（由配置决定） */
	if (total_bytes > sizeof(proprietary_B->data)) {				/* 防止超出数组容量 */
		total_bytes = sizeof(proprietary_B->data);
	}
	memcpy(proprietary_B->data, data, total_bytes);					/* 存数据 */
	proprietary_B->from_ecu_address = SA;							/* 记录来源地址 */
  if (Callback_Function_Application) {								/* 有回调就通知业务层 */
    SAE_Application_Info info;
    info.type = PROPRIETARY_B;										/* 类型：自定义 B */
    info.proprietary_b = proprietary_B;								/* 注意这里给的是具体某个 PGN 的槽位指针 */
    Callback_Function_Application(info);
  }
}