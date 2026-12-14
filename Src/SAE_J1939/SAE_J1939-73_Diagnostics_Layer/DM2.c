/*
 * DM2.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM2 历史故障码，PGN 0xFECB】和 DM1 的格式完全一样，区别只在“含义”：
 *   DM1 = 现在正在发生的故障（会亮灯）
 *   DM2 = 以前发生过、现在已经消失的故障（不亮灯，修车时用来查历史）
 * 因此 DM2 不周期广播，只有别人请求（REQUEST 0xFECB）时才回答一次。
 * 把本文件和 DM1.c 对照着看，只有 PGN 和 dm1/dm2 字段名不同。
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* 各层头文件 */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求与 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/* * 向另一个 ECU 请求 DM2（历史故障码）* PGN: 0x00FECB (65227) */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM2(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_DM2);				/* 索取对方的历史故障码 */
}

/* * 应答别 ECU 对本机 DM2 的请求 * PGN: 0x00FECB (65227) */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM2(J1939 *j1939, uint8_t DA) {
	if(j1939->this_dm.errors_dm2_active < 2) {						/* 0~1 条历史故障，单帧够用 */
		uint32_t ID = (0x18FECB << 8) | j1939->information_this_ECU.this_ECU_address;	/* 注意 PGN 是 0xFECB，不是 DM1 的 0xFECA */
		uint8_t data[8];
		data[0] = (j1939->this_dm.dm2.SAE_lamp_status_malfunction_indicator << 6) | (j1939->this_dm.dm2.SAE_lamp_status_red_stop << 4) | (j1939->this_dm.dm2.SAE_lamp_status_amber_warning << 2) | (j1939->this_dm.dm2.SAE_lamp_status_protect_lamp);	/* 第 1 字节：灯状态（DM2 里这些灯位按标准应全为 0 或不使用） */
		data[1] = (j1939->this_dm.dm2.SAE_flash_lamp_malfunction_indicator << 6) | (j1939->this_dm.dm2.SAE_flash_lamp_red_stop << 4) | (j1939->this_dm.dm2.SAE_flash_lamp_amber_warning << 2) | (j1939->this_dm.dm2.SAE_flash_lamp_protect_lamp);	/* 第 2 字节：灯闪烁状态 */
		data[2] = j1939->this_dm.dm2.SPN[0];						/* SPN 低字节 */
		data[3] = j1939->this_dm.dm2.SPN[0] >> 8;					/* SPN 中字节 */
		data[4] = ((j1939->this_dm.dm2.SPN[0] >> 11) & 0b11100000) | j1939->this_dm.dm2.FMI[0];	/* SPN 高 3 位 + FMI */
		data[5] = (j1939->this_dm.dm2.SPN_conversion_method[0] << 7) | j1939->this_dm.dm2.occurrence_count[0];	/* 换算方法 + 发生次数 */
		data[6] = 0xFF;													/* 保留位 */
		data[7] = 0xFF;													/* 保留位 */
		return CAN_Send_Message(ID, data);							/* 单帧发出 */
	} else {
		/* 超长报文——把数据装进 TP 缓冲 */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = (j1939->this_dm.errors_dm2_active *4) +2 ;					/* 2 字节灯 + 4×条数 */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 算包数 */

		/* 把灯状态装进前 2 字节 */
		j1939->this_ecu_tp_dt.data[0] = (j1939->this_dm.dm2.SAE_lamp_status_malfunction_indicator << 6) | (j1939->this_dm.dm2.SAE_lamp_status_red_stop << 4) | (j1939->this_dm.dm2.SAE_lamp_status_amber_warning << 2) | (j1939->this_dm.dm2.SAE_lamp_status_protect_lamp);	/* 前 2 字节放灯状态 */
		j1939->this_ecu_tp_dt.data[1] = (j1939->this_dm.dm2.SAE_flash_lamp_malfunction_indicator << 6) | (j1939->this_dm.dm2.SAE_flash_lamp_red_stop << 4) | (j1939->this_dm.dm2.SAE_flash_lamp_amber_warning << 2) | (j1939->this_dm.dm2.SAE_flash_lamp_protect_lamp);	/* 第 2 字节：闪烁位（注意别漏掉最后一组括号） */
		/* 把 DTC 装进 TP 数据包 */
		uint8_t i;
		for (i = 0; i < j1939->this_dm.errors_dm2_active; i++){		/* 每条故障 4 字节 */
			j1939->this_ecu_tp_dt.data[i*4 + 2] = j1939->this_dm.dm2.SPN[i];						/* SPN 低字节 */
			j1939->this_ecu_tp_dt.data[i*4 + 3] = j1939->this_dm.dm2.SPN[i] >> 8;					/* SPN 中字节 */
			j1939->this_ecu_tp_dt.data[i*4 + 4] = ((j1939->this_dm.dm2.SPN[i] >> 11) & 0b11100000) | j1939->this_dm.dm2.FMI[i];	/* SPN 高 3 位 + FMI */
			j1939->this_ecu_tp_dt.data[i*4 + 5] = (j1939->this_dm.dm2.SPN_conversion_method[i] << 7) | j1939->this_dm.dm2.occurrence_count[i];	/* 换算方法 + 次数 */
		}

		/* 发送 TP.CM（会话管理帧） */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_DM2;	/* 这批包属于 DM2 */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* 如果是广播，控制字节要用 BAM 的值 */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 发 TP.CM */
		if(status != STATUS_SEND_OK){
			return status;
		}

		/* 判断是否直接广播发送（BAM） */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* 广播场景直接连发 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);
		}
		return status;
	}
}

/* * 存放其他 ECU 最近一次的 DM2 信息，至少能知道它历史上有几个故障 * PGN: 0x00FECB (65227) */
void SAE_J1939_Read_Response_Request_DM2(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t errors_dm2_active) {
	/* 若本次活动 DTC 比上次少，先清空列表，避免旧故障码残留 */
	if (errors_dm2_active < j1939->from_other_ecu_dm.errors_dm2_active) {	/* 本次条数比上次少，先清掉残留 */
		memset(&j1939->from_other_ecu_dm.dm2.SPN, 0, sizeof(j1939->from_other_ecu_dm.dm2.SPN)); 	/* 把 dm1 的所有字段清 0 */
	}

	/* 解析灯状态 */
	j1939->from_other_ecu_dm.dm2.SAE_lamp_status_malfunction_indicator = data[0] >> 6;				/* bit7~6：故障指示灯 */
	j1939->from_other_ecu_dm.dm2.SAE_lamp_status_red_stop = (data[0] >> 4) & 0b00000011;			/* bit5~4：红色停车灯 */
	j1939->from_other_ecu_dm.dm2.SAE_lamp_status_amber_warning = (data[0] >> 2) & 0b00000011;		/* bit3~2：琥珀色警告灯 */
	j1939->from_other_ecu_dm.dm2.SAE_lamp_status_protect_lamp = data[0] & 0b00000011;				/* bit1~0：保护灯 */
	j1939->from_other_ecu_dm.dm2.SAE_flash_lamp_malfunction_indicator = data[1] >> 6;				/* 第 2 字节：闪烁位 */
	j1939->from_other_ecu_dm.dm2.SAE_flash_lamp_red_stop = (data[1] >> 4) & 0b00000011;
	j1939->from_other_ecu_dm.dm2.SAE_flash_lamp_amber_warning = (data[1] >> 2) & 0b00000011;
	j1939->from_other_ecu_dm.dm2.SAE_flash_lamp_protect_lamp = data[1] & 0b00000011;

	/* 解析最多 MAX_DM_FIELD 个历史（曾经活动）DTC */
	uint8_t i;
	for (i = 0; i < errors_dm2_active && i < MAX_DM_FIELD; i++){	/* 逐条解析，最多 MAX_DM_FIELD 条 */
		j1939->from_other_ecu_dm.dm2.SPN[i] = ((data[(i*4)+4] & 0b11100000) << 11) | (data[(i*4)+3] << 8) | data[(i*4)+2];	/* 拼 19 位 SPN */
		j1939->from_other_ecu_dm.dm2.FMI[i] = data[(i*4)+4] & 0b00011111;						/* 低 5 位 = FMI */
		j1939->from_other_ecu_dm.dm2.SPN_conversion_method[i] = data[(i*4)+5] >> 7;				/* bit7 = 换算方法 */
		j1939->from_other_ecu_dm.dm2.occurrence_count[i] = data[(i*4)+5] & 0b01111111;			/* bit6-0 = 发生次数 */
		j1939->from_other_ecu_dm.dm2.from_ecu_address[i] = SA;									/* 记录来源 */
	}

	/* 记录历史故障列表里的 DTC 个数 */
	if (errors_dm2_active == 1 && j1939->from_other_ecu_dm.dm2.SPN[0] == 0) {	/* SPN=0 表示“没有历史故障” */
		j1939->from_other_ecu_dm.errors_dm2_active = 0;
	} else if (j1939->from_other_ecu_dm.errors_dm2_active < errors_dm2_active) {	/* 只在变多时更新计数 */
		j1939->from_other_ecu_dm.errors_dm2_active = errors_dm2_active;
	}
}