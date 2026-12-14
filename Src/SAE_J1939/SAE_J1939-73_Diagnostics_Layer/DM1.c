/*
 * DM1.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM1 当前活动故障码，PGN 0xFECA】车上最常用的诊断报文，通常 1 秒广播一次。
 * 数据布局：前 2 字节是“指示灯状态”，之后每个故障占 4 字节（叫一个 DTC）：
 *
 *   字节1 data[0] 灯状态：bit7-6 故障灯、bit5-4 红色停车灯、bit3-2 黄色警告灯、bit1-0 保护灯
 *   字节2 data[1] 闪烁状态：同上 4 个灯的闪烁位
 *   之后每组 4 字节：
 *     data[2] SPN 低 8 位
 *     data[3] SPN 中 8 位
 *     data[4] bit7-5 = SPN 高 3 位，bit4-0 = FMI（共 19 位 SPN + 5 位 FMI）
 *     data[5] bit7 = SPN 换算方法，bit6-0 = 发生次数
 *
 * 一帧最多只能放 1 个 DTC（2+4=6 字节，还剩 2 字节），
 * 所以多个故障时，标准允许用 TP 多帧把一串 DTC 连起来发（本库就支持这种“TP 版 DM1”）。
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/*
 * Request DM1 from another ECU
 * PGN: 0x00FECA (65226)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM1(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_DM1);				/* 让对方把当前故障码报一遍 */
}

/*
 * Response the request of DM1 information to other ECU about this ECU
 * PGN: 0x00FECA (65226)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM1(J1939* j1939, uint8_t DA) {
	if(j1939->this_dm.errors_dm1_active < 2) {						/* 0 个或 1 个故障：单帧就够 */
		uint32_t ID = (0x18FECA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 优先级 6 + PGN 0xFECA + 源地址 */
		uint8_t data[8];											/* 8 字节数据场 */
		data[0] = (j1939->this_dm.dm1.SAE_lamp_status_malfunction_indicator << 6) | (j1939->this_dm.dm1.SAE_lamp_status_red_stop << 4) | (j1939->this_dm.dm1.SAE_lamp_status_amber_warning << 2) | (j1939->this_dm.dm1.SAE_lamp_status_protect_lamp);	/* 4 个灯状态各占 2 bit，从高到低拼成 1 字节 */
		data[1] = (j1939->this_dm.dm1.SAE_flash_lamp_malfunction_indicator << 6) | (j1939->this_dm.dm1.SAE_flash_lamp_red_stop << 4) | (j1939->this_dm.dm1.SAE_flash_lamp_amber_warning << 2) | (j1939->this_dm.dm1.SAE_flash_lamp_protect_lamp);	/* 第 2 字节：4 个灯的闪烁位，拼法同上 */
		data[2] = j1939->this_dm.dm1.SPN[0];						/* 第 3 字节：SPN 低 8 位 */
		data[3] = j1939->this_dm.dm1.SPN[0] >> 8;					/* 第 4 字节：SPN 中 8 位（右移 8 位，自动截断成低 8 位） */
		data[4] = ((j1939->this_dm.dm1.SPN[0] >> 11) & 0b11100000) | j1939->this_dm.dm1.FMI[0];	/* 第 5 字节：SPN 最高的 3 位放 bit7-5，低 5 位放 FMI */
		data[5] = (j1939->this_dm.dm1.SPN_conversion_method[0] << 7) | j1939->this_dm.dm1.occurrence_count[0];	/* 第 6 字节：bit7 换算方法，bit6-0 发生次数 */
		data[6] = 0xFF;													/* Reserved */	/* 没有更多故障，剩下的字节填 0xFF */
		data[7] = 0xFF;													/* Reserved */
		return CAN_Send_Message(ID, data);							/* 单帧发出 */
	} else {
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = (j1939->this_dm.errors_dm1_active *4) +2 ;				/* set total message size where each DTC is 4 btyes, plus 2 bytes for the lamp code */	/* 总长 = 2 字节灯 + 4×故障数 */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 算包数 */

		/* Load lamp data to first two bytes */
		j1939->this_ecu_tp_dt.data[0] = (j1939->this_dm.dm1.SAE_lamp_status_malfunction_indicator << 6) | (j1939->this_dm.dm1.SAE_lamp_status_red_stop << 4) | (j1939->this_dm.dm1.SAE_lamp_status_amber_warning << 2) | (j1939->this_dm.dm1.SAE_lamp_status_protect_lamp);	/* 灯状态放最前 2 字节，和单帧格式完全一致 */
		j1939->this_ecu_tp_dt.data[1] = (j1939->this_dm.dm1.SAE_flash_lamp_malfunction_indicator << 6) | (j1939->this_dm.dm1.SAE_flash_lamp_red_stop << 4) | (j1939->this_dm.dm1.SAE_flash_lamp_amber_warning << 2) | (j1939->this_dm.dm1.SAE_flash_lamp_protect_lamp);
		/* Load DTCs into TP data package */
		uint8_t i;
		for (i = 0; i < j1939->this_dm.errors_dm1_active; i++){		/* 逐个故障写入 4 字节 */
			j1939->this_ecu_tp_dt.data[i*4 + 2] = j1939->this_dm.dm1.SPN[i];						/* 偏移 4i+2：SPN 低字节（+2 是因为前面占了 2 字节灯） */
			j1939->this_ecu_tp_dt.data[i*4 + 3] = j1939->this_dm.dm1.SPN[i] >> 8;					/* 偏移 4i+3：SPN 中字节 */
			j1939->this_ecu_tp_dt.data[i*4 + 4] = ((j1939->this_dm.dm1.SPN[i] >> 11) & 0b11100000) | j1939->this_dm.dm1.FMI[i];	/* 偏移 4i+4：SPN 高 3 位 + FMI */
			j1939->this_ecu_tp_dt.data[i*4 + 5] = (j1939->this_dm.dm1.SPN_conversion_method[i] << 7) | j1939->this_dm.dm1.occurrence_count[i];	/* 偏移 4i+5：换算方法 + 次数 */
		}

		/* Send TP CM */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_DM1;	/* 这些包拼起来是 DM1 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */	/* 广播用 BAM */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
		if(status != STATUS_SEND_OK){
			return status;
		}

		/* Check if we are going to send it directly (BAM) */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* BAM 直接连发 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;
	}
}

/*
 * Store the last DM1 information about other ECU. At least we know how many errors are active
 * PGN: 0x00FECA (65226)
 */
void SAE_J1939_Read_Response_Request_DM1(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t errors_dm1_active) {
	/* If there are fewer active DTCs than previous, clear the list so old DTCs do not remain after parsing the new ones*/
	if (errors_dm1_active < j1939->from_other_ecu_dm.errors_dm1_active) {	/* 这次故障数比上次少，说明有故障恢复了 */
		memset(&j1939->from_other_ecu_dm.dm1.SPN, 0, sizeof(j1939->from_other_ecu_dm.dm1.SPN)); 	/* This set all fields of dm1 to 0 */	/* 先清掉旧的 SPN，避免残留“已消失的故障”被误读 */
	}

	/* Decode lamp status */
	j1939->from_other_ecu_dm.dm1.SAE_lamp_status_malfunction_indicator = data[0] >> 6;				/* 取 bit7-6：故障灯状态 */
	j1939->from_other_ecu_dm.dm1.SAE_lamp_status_red_stop = (data[0] >> 4) & 0b00000011;			/* 取 bit5-4：红色停车灯 */
	j1939->from_other_ecu_dm.dm1.SAE_lamp_status_amber_warning = (data[0] >> 2) & 0b00000011;		/* 取 bit3-2：黄色警告灯 */
	j1939->from_other_ecu_dm.dm1.SAE_lamp_status_protect_lamp = data[0] & 0b00000011;				/* 取 bit1-0：保护灯 */
	j1939->from_other_ecu_dm.dm1.SAE_flash_lamp_malfunction_indicator = data[1] >> 6;				/* 第 2 字节同理：故障灯是否闪 */
	j1939->from_other_ecu_dm.dm1.SAE_flash_lamp_red_stop = (data[1] >> 4) & 0b00000011;				/* 红灯是否闪 */
	j1939->from_other_ecu_dm.dm1.SAE_flash_lamp_amber_warning = (data[1] >> 2) & 0b00000011;			/* 黄灯是否闪 */
	j1939->from_other_ecu_dm.dm1.SAE_flash_lamp_protect_lamp = data[1] & 0b00000011;					/* 保护灯是否闪 */

	/* Read and Decode DTC info for up to MAX_DM_FIELD active DTCs */
	uint8_t i;
	for (i = 0; i < errors_dm1_active && i < MAX_DM_FIELD; i++){	/* 最多解析 MAX_DM_FIELD 个，防止写越界 */
		j1939->from_other_ecu_dm.dm1.SPN[i] = ((data[(i*4)+4] & 0b11100000) << 11) | (data[(i*4)+3] << 8) | data[(i*4)+2];	/* 拼 19 位 SPN：高 3 位左移 11、中 8 位左移 8、低 8 位直接拼 */
		j1939->from_other_ecu_dm.dm1.FMI[i] = data[(i*4)+4] & 0b00011111;						/* 低 5 位就是 FMI */
		j1939->from_other_ecu_dm.dm1.SPN_conversion_method[i] = data[(i*4)+5] >> 7;				/* bit7：SPN 换算方法 */
		j1939->from_other_ecu_dm.dm1.occurrence_count[i] = data[(i*4)+5] & 0b01111111;			/* bit6-0：发生次数（最大 126） */
		j1939->from_other_ecu_dm.dm1.from_ecu_address[i] = SA;									/* 这个故障是哪个 ECU 报的 */
	}

	/* Check if we have no fault cause
	 * When there is a single DM1 code, and the SPN is 0, this signals all DM1 messages have cleared and no active messages are left */
	if (errors_dm1_active == 1 && j1939->from_other_ecu_dm.dm1.SPN[0] == 0) {	/* 约定：SPN=0 且只有一条，表示“我现在没有任何故障” */
		j1939->from_other_ecu_dm.errors_dm1_active = 0;				/* 把活动故障数清零，界面上“故障灯”就该灭了 */
	} else if (j1939->from_other_ecu_dm.errors_dm1_active < errors_dm1_active) {	/* 否则只在故障数变多时更新计数 */
		j1939->from_other_ecu_dm.errors_dm1_active = errors_dm1_active;
	}
}