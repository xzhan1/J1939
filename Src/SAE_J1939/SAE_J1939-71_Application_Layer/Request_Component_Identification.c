/*
 * Request_Component_Identification.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【部件标识 0xFEEB】和 ECU 标识(0xFDC5)写法一模一样，只是 4 个字段换成了：
 * 生产日期 + 型号名称 + 序列号 + 部件名称。读懂一个就等于读懂另一个。
 */

#include "Application_Layer.h"										/* 应用层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Request component identification to another ECU
 * PGN: 0x00FEEB (65259)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Component_Identification(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_COMPONENT_IDENTIFICATION);	/* 发一帧请求，索取 0xFEEB */
}

/*
 * Response the request of the component identification about this ECU
 * PGN: 0x00FEEB (65259)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Component_Identification(J1939* j1939, uint8_t DA){
	/* Find the length of the array fields */
	uint8_t length_of_each_field = j1939->information_this_ECU.this_identifications.component_identification.length_of_each_field;	/* 每段长度 L */
	if (length_of_each_field < 2) {									/* L=1：4 段共 4 字节，单帧可发 */
		/* If each field have the length 1, then we can send component identification as it was a normal message */
		uint32_t ID = (0x18FEEB << 8) | j1939->information_this_ECU.this_ECU_address;	/* 单帧 ID */
		uint8_t data[8];
		data[0] = j1939->information_this_ECU.this_identifications.component_identification.component_product_date[0];	/* 字段 1：生产日期首字节 */
		data[1] = j1939->information_this_ECU.this_identifications.component_identification.component_model_name[0];	/* 字段 2：型号名称 */
		data[2] = j1939->information_this_ECU.this_identifications.component_identification.component_serial_number[0];	/* 字段 3：序列号 */
		data[3] = j1939->information_this_ECU.this_identifications.component_identification.component_unit_name[0];	/* 字段 4：部件名称 */
		data[4] = 0xFF;													 /* Reserved */	/* 剩下 4 字节保留 */
		data[5] = 0xFF;													 /* Reserved */
		data[6] = 0xFF;													 /* Reserved */
		data[7] = 0xFF;													 /* Reserved */
		return CAN_Send_Message(ID, data);							/* 一帧发完 */
	} else {
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 0;	/* 计数器清零 */
		uint8_t i;
		for(i = 0; i < length_of_each_field; i++) {					/* 4 段按 “偏移 = 段号 × L” 排进缓冲区 */
			j1939->this_ecu_tp_dt.data[i] = j1939->information_this_ECU.this_identifications.component_identification.component_product_date[i];			/* 第 1 段 @ 0 */
			j1939->this_ecu_tp_dt.data[length_of_each_field + i] = j1939->information_this_ECU.this_identifications.component_identification.component_model_name[i];		/* 第 2 段 @ L */
			j1939->this_ecu_tp_dt.data[length_of_each_field*2 + i] = j1939->information_this_ECU.this_identifications.component_identification.component_serial_number[i];	/* 第 3 段 @ 2L */
			j1939->this_ecu_tp_dt.data[length_of_each_field*3 + i] = j1939->information_this_ECU.this_identifications.component_identification.component_unit_name[i];		/* 第 4 段 @ 3L */
			j1939->this_ecu_tp_cm.total_message_size_being_transmitted += 4;	/* 每轮写 4 字节 */
		}

		/* Send TP CM */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 算包数 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_COMPONENT_IDENTIFICATION;	/* 这批包的 PGN = 0xFEEB */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */	/* 广播用 BAM，点对点用 RTS */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
		if(status != STATUS_SEND_OK){
			return status;
		}

		/* Check if we are going to send it directly (BAM) */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* BAM 直接连发数据 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;												/* RTS 等对方 CTS */
	}
}

/*
 * Store the component identification about other ECU
 * PGN: 0x00FEEB (65259)
 */
void SAE_J1939_Read_Response_Request_Component_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	/* Component identification have 4 fixed fields in the J1939 struct */
	uint8_t i, length_of_each_field = j1939->from_other_ecu_identifications.component_identification.length_of_each_field;	/* 接收侧段长 */
	if (length_of_each_field > MAX_IDENTIFICATION) {				/* 防越界 */
		length_of_each_field = MAX_IDENTIFICATION;
	}
	for(i = 0; i < length_of_each_field; i++) {						/* 把连续缓冲区按段长切回 4 个字段 */
		j1939->from_other_ecu_identifications.component_identification.component_product_date[i] = data[i];						/* 段 1 */
		j1939->from_other_ecu_identifications.component_identification.component_model_name[i] = data[i + length_of_each_field];	/* 段 2 */
		j1939->from_other_ecu_identifications.component_identification.component_serial_number[i] = data[i + length_of_each_field*2];	/* 段 3 */
		j1939->from_other_ecu_identifications.component_identification.component_unit_name[i] = data[i + length_of_each_field*3];		/* 段 4 */
	}
	j1939->from_other_ecu_identifications.component_identification.from_ecu_address = SA;	/* 记录来源 */
  if (Callback_Function_Application) {								/* 有回调就通知业务层 */
    SAE_Application_Info info;
    info.type = IDENTIFICATION_COMPONENT;							/* 类型：部件标识 */
    info.component_identification = &j1939->from_other_ecu_identifications.component_identification;
    Callback_Function_Application(info);
  }
}