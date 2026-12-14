/*
 * Request_Proprietary.c
 *
 *  Created on: 25 December 2023
 *      Author: Daniel Mårtensson
 *
 * 【厂商自定义 A，PGN 0xEF00】标准只规定了“这个 PGN 可以用来传厂家私有数据”，
 * 里面每个字节什么意思由你自己定义，所以协议栈只做搬运，不做解析。
 * 典型用途：给自家设备传参数、下命令、传标定数据。
 * 数据长度 ≤ 8 字节走单帧；> 8 字节走 TP 多帧。
 *
 * 【注意 ID】本库固定用 0x14EF23：优先级 5、PGN 0xEF00、目标地址 0x23。
 * 这是作者例程里写死的对端地址，实际项目里应改成真实 DA，否则报文发给别人。
 */

#include "Application_Layer.h"										/* 应用层头文件 */

 /* 各层头文件 */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/* * 向另一个 ECU 请求 Proprietary A 数据 * PGN: 0x00EF00 (61184) */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Proprietary_A(J1939* j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_PROPRIETARY_A);	/* 发一帧请求：把你的私有数据给我 */
}

/* * 应答别 ECU 对 Proprietary A 的请求 * PGN: 0x00EF00 (61184) */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Proprietary_A(J1939* j1939, uint8_t DA) {
	/* 先算出各变长字段的实际长度 */
	uint16_t length_of_each_field = j1939->this_proprietary.proprietary_A.total_bytes;	/* 本机要发的私有数据长度 */
	if (length_of_each_field < 9) {									/* ≤ 8 字节，单帧足够 */
		/* 若每个字段长度都不超过 8 字节，Proprietary A 就能当普通单帧报文发出去 */
		uint32_t ID = (0x14EF23 << 8) | j1939->information_this_ECU.this_ECU_address;	/* 优先级 5 + PGN 0xEF00 + 目标地址 0x23（写死），再拼本机源地址 */
		uint8_t data[8];											/* 单帧数据场 */
		memcpy(data, j1939->this_proprietary.proprietary_A.data, length_of_each_field);	/* 直接把本机私有数据拷进去，没填满的字节是未定义值 */
		return CAN_Send_Message(ID, data);							/* 一帧发出 */
	}
	else {
		/* 超长报文——把数据装进 TP 缓冲 */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = length_of_each_field;	/* 超过 8 字节，走 TP，总长度 = 数据长度 */
		memcpy(j1939->this_ecu_tp_dt.data, j1939->this_proprietary.proprietary_A.data, length_of_each_field);	/* 把数据整体搬进 TP 发送缓冲区 */
		
		/* 发送 TP.CM（会话管理帧） */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 算包数 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_PROPRIETARY_A;	/* 这批包属于 0xEF00 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; 	/* 广播用 BAM，点对点用 RTS */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
		if (status != STATUS_SEND_OK) {
			return status;
		}

		/* 判断是否直接广播发送（BAM） */
		if (j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM) {	/* BAM 立即连发数据包 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;												/* RTS 等对方 CTS */
	}
}

/* * 存放其他 ECU 的 Proprietary A 数据 * PGN: 0x00EF00 (61184) */
void SAE_J1939_Read_Response_Request_Proprietary_A(J1939* j1939, uint8_t SA, uint8_t data[]) {
	/* Proprietary A 在 J1939 结构体里固定只有 1 个字段 */
	uint16_t total_bytes = j1939->from_other_ecu_proprietary.proprietary_A.total_bytes;	/* 期望长度由本机配置决定（Startup_ECU 里设成 MAX_PROPRIETARY_A） */
	if (total_bytes > sizeof(j1939->from_other_ecu_proprietary.proprietary_A.data)) {	/* 实际长度以数组容量为上限，防止溢出 */
		total_bytes = sizeof(j1939->from_other_ecu_proprietary.proprietary_A.data);
	}
	memcpy(j1939->from_other_ecu_proprietary.proprietary_A.data, data, total_bytes);	/* 拷进接收缓存，内容含义由你的应用自己解释 */
	j1939->from_other_ecu_proprietary.proprietary_A.from_ecu_address = SA;			/* 记录来源地址 */
  if (Callback_Function_Application) {								/* 有回调就通知业务层 */
    SAE_Application_Info info;
    info.type = PROPRIETARY_A;										/* 类型：自定义 A */
    info.proprietary_a = &j1939->from_other_ecu_proprietary.proprietary_A;
    Callback_Function_Application(info);
  }
}