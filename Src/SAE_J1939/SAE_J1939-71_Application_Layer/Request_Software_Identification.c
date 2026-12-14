/*
 * Request_Software_Identification.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【软件标识，PGN 0xFEDA】车上用来读“你这个控制器跑的是哪版软件”，做版本管理必用。
 * 数据布局：第 1 字节是标识长度 N，后面紧跟 N 个 ASCII 字节。
 *   N ≤ 7  → 一帧普通 CAN 报文就能装下（1+N ≤ 8）
 *   N ≥ 8  → 必须走 TP 多帧传输
 * 本文件是“三种操作”的完整模板，其它标识类文件（ECU/部件/自定义）结构完全一样。
 */

#include "Application_Layer.h"										/* 应用层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 需要发送 REQUEST 和 TP 多帧 */
#include "../../Hardware/Hardware.h"								/* CAN_Send_Message 硬件接口 */

/*
 * Send request software identification to another ECU
 * PGN: 0x00FEDA (65242)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_Software_Identification(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_SOFTWARE_IDENTIFICATION);	/* 本质就是发一帧请求报文，被请求的 PGN 填 0xFEDA */
}

/*
 * Response the request of the software identification about this ECU
 * PGN: 0x00FEDA (65242)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_Software_Identification(J1939* j1939, uint8_t DA) {
	uint8_t i, number_of_fields = j1939->information_this_ECU.this_identifications.software_identification.number_of_fields;	/* N：本机软件标识的有效字节数 */
	if (number_of_fields < 9) {										/* 1 字节长度 + 最多 7 字节内容 = 8 字节，单帧能装下 */
		uint32_t ID = (0x18FEDA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 直接拼出完整 ID：0x18FEDA 已经含优先级 6 与 PGN，再左移 8 位给源地址腾出低位 */
		uint8_t data[8];											/* 单帧数据场 */
		data[0] = number_of_fields;									/* 第 1 字节：长度 */
		for(i = 0; i < 7; i++){										/* 固定填 7 字节内容，不够的部分是本机数组里的残留 0 */
			data[i+1] = j1939->information_this_ECU.this_identifications.software_identification.identifications[i];
		}
		return CAN_Send_Message(ID, data);							/* 一帧发完 */
	} else {
		/* Multiple messages - Load data */
		j1939->this_ecu_tp_cm.total_message_size_being_transmitted = 0;	/* 发送缓冲区写指针归零 */
		j1939->this_ecu_tp_dt.data[j1939->this_ecu_tp_cm.total_message_size_being_transmitted++] = number_of_fields;	/* 先把长度字节放进缓冲区，指针 +1 */
		for(i = 0; i < number_of_fields; i++){						/* 再把 N 个标识字节逐个追加 */
			j1939->this_ecu_tp_dt.data[j1939->this_ecu_tp_cm.total_message_size_being_transmitted++] = j1939->information_this_ECU.this_identifications.software_identification.identifications[i];
		}
		/* Send TP CM */
		j1939->this_ecu_tp_cm.number_of_packages_being_transmitted = SAE_J1939_Transport_Protocol_GetNumberOfPackages(j1939->this_ecu_tp_cm.total_message_size_being_transmitted);	/* 按总字节数算出要几个包 */
		j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = PGN_SOFTWARE_IDENTIFICATION;	/* 告诉对方这些包拼起来是 0xFEDA */
		j1939->this_ecu_tp_cm.control_byte = DA == 0xFF ? CONTROL_BYTE_TP_CM_BAM : CONTROL_BYTE_TP_CM_RTS; /* If broadcast, then use BAM control byte */	/* 广播用 BAM，点对点用 RTS 等对方批准 */
		ENUM_J1939_STATUS_CODES status = SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, DA);	/* 先发连接管理帧 */
		if(status != STATUS_SEND_OK){								/* 连接管理帧都没发出去，后面就不用谈了 */
			return status;
		}

		/* Check if we are going to send it directly (BAM) */
		if(j1939->this_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM){	/* BAM 不需要等 CTS，可以立刻连发数据包 */
			j1939->from_other_ecu_tp_cm.control_byte = j1939->this_ecu_tp_cm.control_byte;	/* 发送函数是按“对方发来的控制字节”分支的，这里借用一下字段告诉它走 BAM 分支 */
			return SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, DA);				/* 连发全部 TP.DT */
		}
		return status;												/* RTS 场景：要等对方回 CTS，再由 Read_TP_CM 触发后续发送 */
	}
}

/*
 * Store the software identification about other ECU
 * PGN: 0x00FEDA (65242)
 */
void SAE_J1939_Read_Response_Request_Software_Identification(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_identifications.software_identification.number_of_fields = data[0];			 /* How many fields we have */	/* 第 1 字节是有效长度 */
	j1939->from_other_ecu_identifications.software_identification.from_ecu_address = SA;				/* 记录来源地址 */
	uint8_t i;
	uint8_t n = data[0];										/* 先按对方声明的长度准备拷贝 */
	if (n > 7) n = 7;						 /* a single frame carries at most 7 payload bytes */	/* 单帧最多只有 7 字节内容，防止越读 data[8] */
	if (n > MAX_IDENTIFICATION) n = MAX_IDENTIFICATION;			/* 再防止超出本地数组容量，避免溢出 */
	for(i = 0; i < n; i++){
		j1939->from_other_ecu_identifications.software_identification.identifications[i] = data[i+1];	 /* 1 for the number of fields */	/* 跳过长度字节，逐字节拷贝 */
	}
  if (Callback_Function_Application) {							/* 用户注册过回调才调用，避免空指针 */
    SAE_Application_Info info;									/* 回调参数：类型 + 数据指针 */
    info.type = IDENTIFICATION_SOFTWARE;						/* 告诉回调“这是软件标识” */
    info.software_identification = &j1939->from_other_ecu_identifications.software_identification;	/* 直接指向接收缓存，不复制数据，回调里用完即止 */
    Callback_Function_Application(info);						/* 通知业务层：有新的软件标识到了 */
  }
}