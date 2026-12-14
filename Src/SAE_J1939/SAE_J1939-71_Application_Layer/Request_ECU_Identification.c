/*
 * Request_ECU_Identification.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【ECU 标识 0xFDC5 / VIN 0xFEEC】
 * ECU 标识 = 4 个长度相同的 ASCII 字段首尾相接：零件号 + 序列号 + 安装位置 + ECU 类型。
 * 例如每段 10 字节，整条消息就是 40 字节 → 4 包 TP 传输。
 * VIN 是 17 位 ASCII 车架号，21 字节以内，同样必须走 TP 多帧。
 *
 * 【注意】本库用 length_of_each_field 表示“每段长度”，这是本库为了方便自加的，
 * 标准里 ECU 标识是用 '*' 分隔的，所以对接第三方设备时，长度要按实际报文推算。
 */

#include "Application_Layer.h"										/* 应用层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求报文与 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Request ECU identification to another ECU
 * PGN: 0x00FDC5 (64965)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_ECU_Identification(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_ECU_IDENTIFICATION);	/* 发一帧“请把你 0xFDC5 的数据给我” */
}

/*
 * Response the request of the ECU identification about this ECU
 * PGN: 0x00FDC5 (64965)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_ECU_Identification(J1939* j1939, uint8_t DA) {
	/* Find the length of the array fields */
	uint8_t length_of_each_field = j1939->information_this_ECU.this_identifications.ecu_identification.length_of_each_field;	/* 每个字段的字节数 */
	if (length_of_each_field < 2) {									/* 每段只有 1 字节 → 4 段共 4 字节，单帧放得下 */
		/* If each field have the length 1, then we can send ECU identification as it was a normal message */
		uint32_t ID = (0x18FDC5 << 8) | j1939->information_this_ECU.this_ECU_address;	/* 单帧 ID：优先级 6 + PGN 0xFDC5 + 源地址 */
		uint8_t data[8];											/* 单帧数据场 */
		data[0] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_part_number[0];	/* 字段 1：零件号第 1 字节 */
		data[1] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_serial_number[0];	/* 字段 2：序列号 */
		data[2] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_location[0];		/* 字段 3：安装位置 */
		data[3] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_type[0];			/* 字段 4：ECU 类型 */
		data[4] = 0xFF;													 /* Reserved */	/* 剩余字节填 0xFF */
		data[5] = 0xFF;													 /* Reserved */
		data[6] = 0xFF;													 /* Reserved */
		data[7] = 0xFF;													 /* Reserved */
		return CAN_Send_Message(ID, data);							/* 单帧发出 */
	} else {
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 0;	/* 总字节数计数器归零 */
		uint8_t i;
		for(i = 0; i < length_of_each_field; i++) {					/* 逐字节把 4 个字段“交织”着排进缓冲区 */
			j1939->this_ecu_tp_dt.data[i] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_part_number[i];							/* 第 1 段：偏移 0*L + i */
			j1939->this_ecu_tp_dt.data[length_of_each_field + i] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_serial_number[i];	/* 第 2 段：偏移 1*L + i */
			j1939->this_ecu_tp_dt.data[length_of_each_field*2 + i] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_location[i];		/* 第 3 段：偏移 2*L + i */
			j1939->this_ecu_tp_dt.data[length_of_each_field*3 + i] = j1939->information_this_ECU.this_identifications.ecu_identification.ecu_type[i];			/* 第 4 段：偏移 3*L + i */
			j1939->this_ecu_tp_cm.total_message_size_being_transmitted += 4;	/* 每轮写入 4 个字节，所以总数 +4 */
		}

		/* Send TP CM */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 总字节数 → 包数 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_ECU_IDENTIFICATION;	/* 这些包属于 0xFDC5 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */	/* 广播用 BAM，点对点用 RTS */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发连接管理帧 */
		if(status != STATUS_SEND_OK){
			return status;											/* 发失败就把错误码往上抛 */
		}

		/* Check if we are going to send it directly (BAM) */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* BAM 不用等对方批准，直接发数据包 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;	/* 借字段让发送函数走 BAM 分支 */
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;												/* RTS：等 CTS 回来再发 */
	}
}

/*
 * Respond to a VIN request. (Server -> client)
 * PGN: 0x00FEEC (65260)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Vehicle_Identification(J1939* j1939, uint8_t DA) {

	/* Multiple messages - Load data */
	j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 0;	/* VIN 固定 17 字节，一定超过 8 字节，只能走 TP，所以不做单帧分支 */
	uint8_t i;
	for(i = 0; i < j1939->information_this_ECU.this_vehicle_identification.length_of_vin; i++) {	/* 逐字节拷 VIN */
		j1939->this_ecu_tp_dt.data[i] = j1939->information_this_ECU.this_vehicle_identification.vin[i];
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted += 1;	/* 拷一个字节，长度 +1 */
	}
	/* Send TP CM */
	j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 17 字节 → 3 包 */
	j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_VEHICLE_IDENTIFICATION;	/* 这些包属于 0xFEEC */
	j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */
	ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发连接管理帧 */
	if(status != STATUS_SEND_OK){
		return status;
	}
	/* Check if we are going to send it directly (BAM) */
	if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){
		j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
		return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);	/* 广播场景直接连发 */
	}
	return status;
}

/*
 * Store the ECU identification about other ECU
 * PGN: 0x00FDC5 (64965)
 */
void SAE_J1939_Read_Response_Request_ECU_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	/* ECU identification have 6 fixed fields in the J1939 struct */
	uint8_t i, length_of_each_field = j1939->from_other_ecu_identifications.ecu_identification.length_of_each_field;	/* 接收侧的长度，由调用者在 TP 收完时按总长/4 推出来 */
	if (length_of_each_field > MAX_IDENTIFICATION) {				/* 防止超出本地数组，越界会踩坏内存 */
		length_of_each_field = MAX_IDENTIFICATION;
	}
	for(i = 0; i < length_of_each_field; i++) {						/* 按段长把连续缓冲区切回 4 个字段 */
		j1939->from_other_ecu_identifications.ecu_identification.ecu_part_number[i] = data[i];							/* 第 1 段 */
		j1939->from_other_ecu_identifications.ecu_identification.ecu_serial_number[i] = data[i + length_of_each_field];	/* 第 2 段从 L 开始 */
		j1939->from_other_ecu_identifications.ecu_identification.ecu_location[i] = data[i + length_of_each_field*2];		/* 第 3 段从 2L 开始 */
		j1939->from_other_ecu_identifications.ecu_identification.ecu_type[i] = data[i + length_of_each_field*3];			/* 第 4 段从 3L 开始 */
	}
	j1939->from_other_ecu_identifications.ecu_identification.from_ecu_address = SA;	/* 记住是谁发的 */
  if (Callback_Function_Application) {								/* 注册过回调就通知业务层 */
    SAE_Application_Info info;
    info.type = IDENTIFICATION_ECU;									/* 类型：ECU 标识 */
    info.ecu_identification = &j1939->from_other_ecu_identifications.ecu_identification;	/* 指向接收缓存 */
    Callback_Function_Application(info);
  }
}

/*
 * Handle the response of a VIN request coming from a server
 * PGN: 0x00FEEC (65260)
 */
void SAE_J1939_Read_Response_Request_Vehicle_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	uint8_t i;
	for (i = 0; i < j1939->information_this_ECU.this_vehicle_identification.length_of_vin; i++) {	/* 按本机配置的 VIN 长度逐字节拷 */
		j1939->from_other_ecu_identifications.vehicle_identification.vin[i] = data[i];			/* 存进接收缓存里的 VIN 字段 */
	}
	j1939->from_other_ecu_identifications.ecu_identification.from_ecu_address = SA;				/* 记录来源（作者复用了 ECU 标识的地址字段，属于本库的实现细节） */
}