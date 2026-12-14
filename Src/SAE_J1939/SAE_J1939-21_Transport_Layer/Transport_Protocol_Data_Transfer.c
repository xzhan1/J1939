/*
 * Transport_Protocol_Data_Transfer.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【TP.DT 数据传输，PGN 0xEB00】多帧传输里真正装货的车厢，一帧 8 字节：
 *   data[0]    包序号 1~255（0 非法）
 *   data[1~7]  7 个字节的有效数据
 * 所以 N 个字节的消息，需要 ceil(N/7) 个包；最后一包不满时补 0xFF。
 * 接收侧的任务是：把每包 7 字节按“包号 × 7”的位置贴进大缓冲区，
 * 收满之后按 PGN 分派给具体业务函数（这一步在文件末尾的 switch 里）。
 */

#include "Transport_Layer.h"										/* 传输层头文件 */

/* Layers */
#include "../SAE_J1939-81_Network_Management_Layer/Network_Management_Layer.h"	/* 命令式地址：PGN 0xFED8 的内容就是靠 TP 传过来的 */
#include "../SAE_J1939-73_Diagnostics_Layer/Diagnostics_Layer.h"				/* DM1/DM2/DM16 的解析函数 */
#include "../SAE_J1939-71_Application_Layer/Application_Layer.h"				/* 标识类数据的解析函数 */

/*
 * Store the sequence data packages from other ECU
 * PGN: 0x00EB00 (60160)
 */
void SAE_J1939_Read_Transport_Protocol_Data_Transfer(J1939 *j1939, uint8_t SA, uint8_t data[], uint8_t DLC) {
	bool abortCommunication = false;										/* 标记“本次传输要中止”，避免后面继续拼数据 */
	/* Save the sequence data */
	j1939->from_other_ecu_tp_dt.sequence_number = data[0];				/* 记录本包序号 */
	j1939->from_other_ecu_tp_dt.from_ecu_address = SA;					/* 记录是谁发的，中止时还要发回给它 */
	/* Only sequence numbers within the announced package count are valid.
	 * Rejecting 0 also prevents data[0]-1 from wrapping to 255. */
	if (data[0] == 0 || data[0] > j1939->from_other_ecu_tp_cm.number_of_packages_being_transmitted) {	/* 包号 0 非法；包号超过事先宣告的总包数也非法 */
		return;															/* 直接丢弃，不拼数据 */
	}
	/* J1939-21 5.10.4/5.10.1.3: a TP.DT is an 8-byte frame. A short frame is
	 * not a conforming data packet, so do not assemble it. BAM may not abort
	 * (5.10.2.4), while an addressed transfer aborts with reason 0x06. */
	if (DLC != 8) {														/* 长度不足 8 字节的 TP.DT 属于不合规帧，不能拼进消息 */
		if (j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM) {	/* BAM 广播场景下标准不允许发中止帧，只能静默丢弃整次会话 */
			memset(&j1939->from_other_ecu_tp_dt, 0, sizeof(j1939->from_other_ecu_tp_dt));	/* 清空已拼的数据 */
			memset(&j1939->from_other_ecu_tp_cm, 0, sizeof(j1939->from_other_ecu_tp_cm));	/* 清空连接状态，等下一次 BAM */
		} else if (j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_RTS) {	/* 点对点场景下要正式回一帧 ABORT */
			j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_ABORT;			/* 要发中止帧 */
			j1939->this_ecu_tp_cm.connecting_abort_reason = UNEXPECTED_DT_PACKET;	/* 原因：收到了非预期的数据包 */
			j1939->this_ecu_tp_cm.connecting_abort_sender = RESPONDER;				/* 我是应答方（接收方），由我发起中止 */
			SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);		/* 把 ABORT 发给发送方 */
			memset(&j1939->from_other_ecu_tp_dt, 0, sizeof(j1939->from_other_ecu_tp_dt));	/* 清空接收缓存 */
			memset(&j1939->from_other_ecu_tp_cm, 0, sizeof(j1939->from_other_ecu_tp_cm));
		}
		return;															/* 无论如何这帧都不拼 */
	}
	/* A forward sequence-number gap cannot be reassembled in order
	 * (5.10.1.4). BAM discards the session silently (5.10.2.4); the RTS path
	 * keeps its existing BAD_SN abort below. */
	if (j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM &&	/* BAM 场景 */
			data[0] > j1939->this_ecu_tp_cm.next_packet_number_transmitted) {	/* 包号跳号（比如该收 3 却收到 5），数据无法按序拼装 */
		memset(&j1939->from_other_ecu_tp_dt, 0, sizeof(j1939->from_other_ecu_tp_dt));	/* BAM 不能中止，直接丢弃整次会话 */
		memset(&j1939->from_other_ecu_tp_cm, 0, sizeof(j1939->from_other_ecu_tp_cm));
		return;
	}
	uint8_t i, j, index = data[0] - 1;									/* index 从 0 开始，对应包号 1；用于算出数据在大缓冲区里的偏移 */
	for (i = 1; i < 8; i++){											/* 跳过 data[0]（包号），只搬后面 7 个字节 */
		j1939->from_other_ecu_tp_dt.data[index*7 + i-1] = data[i]; /* For every package, we send 7 bytes of data where the first byte data[0] is the sequence number */	/* 第 n 包的第 k 个字节 → 缓冲区 [(n-1)*7 + (k-1)] */
	}
	
	/* Check if The SN has already been received - NOT APPLICABLE FOR BAM*/
	if (j1939->this_ecu_tp_cm.previous_sequence_numbers[data[0]] == true && j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_RTS) {	/* 点对点传输里同一个包号收到两次 = 重复包 */
		j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_ABORT;			/* 重复包说明链路有问题，中止本次传输 */
		j1939->this_ecu_tp_cm.connecting_abort_reason = DUPLICATE_SN;			/* 原因：包号重复 */
		j1939->this_ecu_tp_cm.connecting_abort_sender = RESPONDER;				/* 由接收方发起 */
		SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);		/* 把 ABORT 发回给发送方 */
		abortCommunication = true;												/* 标记中止，后面不再拼数据 */
	} /* Check if the received frame has the correct sequence number - NOT APPLICABLE FOR BAM*/
	else if (j1939->this_ecu_tp_cm.next_packet_number_transmitted != j1939->from_other_ecu_tp_dt.sequence_number && j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_RTS) {	/* 收到包的序号和期望的不一致 = 乱序/丢包 */
		j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_ABORT;			/* 同样中止 */
		j1939->this_ecu_tp_cm.connecting_abort_reason = BAD_SN;					/* 原因：包号错误 */
		j1939->this_ecu_tp_cm.connecting_abort_sender = RESPONDER;
		SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);
		abortCommunication = true;
	}
	/* Check for more abort reasons... */										/* 需要的话可以在这里补更多中止条件 */

	if (!abortCommunication) {													/* 检查都通过，才开始正式接收 */
		/* After checking, we can put the SN in the previously received SNs */
		j1939->this_ecu_tp_cm.previous_sequence_numbers[data[0]] = true;		/* 记录“这个包我收过了”，用于检测重复包 */

		/* Check if we have completed our message - Return = Not completed */
		if (j1939->from_other_ecu_tp_cm.number_of_packages_being_transmitted != j1939->from_other_ecu_tp_dt.sequence_number || j1939->from_other_ecu_tp_cm.number_of_packages_being_transmitted == 0){	/* 当前包号 ≠ 总包数，说明还没收完 */
			if (j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_RTS) {	/* 点对点：每收一包就回一次 CTS，把窗口推进一格 */
				/* Send new CTS */
				j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_CTS;	/* 继续允许对方发送 */
				j1939->this_ecu_tp_cm.next_packet_number_transmitted++;			/* 期望的下一包号 +1 */
				SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);	/* 把新的 CTS 发出去 */
			} else if (j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_BAM &&
					data[0] == j1939->this_ecu_tp_cm.next_packet_number_transmitted) {	/* 广播：没有应答，只能自己维护“期望下一包” */
				/* Track the next expected SN for a BAM session as well */
				j1939->this_ecu_tp_cm.next_packet_number_transmitted++;			/* 期望包号 +1，用于发现跳号 */
			}
			return;																/* 还没收完，先返回，等下一包 */
		}


		/* Our message are complete - Build it and call it complete_data[total_message_size] */
		uint32_t PGN = j1939->from_other_ecu_tp_cm.PGN_of_the_packeted_message;	/* 收完了，先看看这条消息是什么 PGN */
		uint16_t total_message_size = j1939->from_other_ecu_tp_cm.total_message_size_being_transmitted;	/* 消息真实长度（不是 7 的整数倍，末包有填充） */
		uint8_t complete_data[MAX_TP_DT];										/* 拼装后的完整消息，最大 1785 字节 */
		uint16_t inserted_bytes = 0;											/* 已经拷了多少字节 */
		for (i = 0; i < j1939->from_other_ecu_tp_dt.sequence_number; i++){		/* 逐包装箱：注意这里用 sequence_number 当包数（等于总包数） */
			for (j = 0; j < 7; j++){											/* 每包 7 字节 */
				if (inserted_bytes < total_message_size){						/* 只拷到真实长度为止，丢掉末包的 0xFF 填充 */
					complete_data[inserted_bytes++] = j1939->from_other_ecu_tp_dt.data[i*7 + j];	/* 逐字节搬运，拼成连续缓冲区 */
				}
			}
		}

		/* Send an end of message ACK back */
		if(j1939->from_other_ecu_tp_cm.control_byte == CONTROL_BYTE_TP_CM_RTS){	/* 点对点传输要给发送方一个“收完了”的确认 */
			j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_EndOfMsgACK;	/* 19 = EOM_ACK */
			j1939->this_ecu_tp_cm.total_number_of_bytes_received = j1939->from_other_ecu_tp_cm.total_message_size_being_transmitted;	/* 回填收到的字节数 */
			j1939->this_ecu_tp_cm.total_number_of_packages_received = j1939->from_other_ecu_tp_dt.sequence_number;	/* 回填收到的包数 */
			SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);
		}
		/* Check what type of function that message want this ECU to do */
		switch (PGN) {															/* 按 PGN 把拼好的数据交给对应业务解析函数 */
			case PGN_COMMANDED_ADDRESS:
				SAE_J1939_Read_Commanded_Address(j1939, complete_data);								/* Insert new name and new address to this ECU */	/* 命令式地址：换 NAME、换地址 */
				break;
			case PGN_DM1:
				SAE_J1939_Read_Response_Request_DM1(j1939, SA, complete_data, (total_message_size-2)/4); 	/* Number of DTCs = 4 bytes per DTC excluding 2 bytes for the lamp */	/* 前 2 字节是灯状态，之后每个故障占 4 字节 */
				break;
			case PGN_DM2:
				SAE_J1939_Read_Response_Request_DM2(j1939, SA, complete_data, (total_message_size-2)/4); 	/* Number of DTCs = 4 bytes per DTC excluding 2 bytes for the lamp */
				break;
			case PGN_DM16:
				SAE_J1939_Read_Binary_Data_Transfer_DM16(j1939, SA, complete_data);					/* 内存读写的二进制数据块 */
				break;
			case PGN_SOFTWARE_IDENTIFICATION:
				SAE_J1939_Read_Response_Request_Software_Identification(j1939, SA, complete_data);	/* 软件版本字符串 */
				break;
			case PGN_ECU_IDENTIFICATION: {
				j1939->from_other_ecu_identifications.ecu_identification.length_of_each_field =		/* 4 个字段长度相同，用总长除以 4 推出来 */
						total_message_size/4 > MAX_IDENTIFICATION ? MAX_IDENTIFICATION : total_message_size/4;	/* 超过上限就截断到 MAX_IDENTIFICATION */
				SAE_J1939_Read_Response_Request_ECU_Identification(j1939, SA, complete_data);
				break;
			}
			case PGN_COMPONENT_IDENTIFICATION: {
				j1939->from_other_ecu_identifications.component_identification.length_of_each_field =	/* 同理推出部件标识的字段长度 */
						total_message_size/4 > MAX_IDENTIFICATION ? MAX_IDENTIFICATION : total_message_size/4;
				SAE_J1939_Read_Response_Request_Component_Identification(j1939, SA, complete_data);
				break;
			}
			case PGN_PROPRIETARY_A:
				SAE_J1939_Read_Response_Request_Proprietary_A(j1939, SA, complete_data);				/* 厂商自定义 A（大数据版本） */
				break;
			case PGN_VEHICLE_IDENTIFICATION:
				SAE_J1939_Read_Response_Request_Vehicle_Identification(j1939, SA, complete_data);		/* 17 位 VIN */
				break;
				/* Add more here */																/* 新增 PGN 就在这里加 case */
			default:
				if (((PGN >= PGN_PROPRIETARY_B_START) && (PGN <= PGN_PROPRIETARY_B_END)) ||			/* 落在自定义 B 区间的按 B 类处理 */
					((PGN >= PGN_PROPRIETARY_B2_START) && (PGN <= PGN_PROPRIETARY_B2_END))) {
					SAE_J1939_Read_Response_Request_Proprietary_B(j1939, SA, PGN, complete_data);
					}
				break;
		}

		/* Delete TP DT and TP CM */
		memset(&j1939->from_other_ecu_tp_dt, 0, sizeof(j1939->from_other_ecu_tp_dt));	/* 本次会话结束，清空数据缓存，为下一条大数据腾地方 */
		memset(&j1939->from_other_ecu_tp_cm, 0, sizeof(j1939->from_other_ecu_tp_cm));	/* 同时清空连接状态 */
	}
}

/*
 * Send sequence data packages to other ECU that we have loaded
 * PGN: 0x00EB00 (60160)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Transport_Protocol_Data_Transfer(J1939 *j1939, uint8_t DA){
	uint32_t ID = (0x1CEB << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x1C=优先级 7，0xEB=PF(0xEB00)；DA 放 PS；末字节本机地址 */
	uint8_t i, j, package[8];										/* package 就是一帧 8 字节：1 字节序号 + 7 字节数据 */
	uint16_t bytes_sent = 0;										/* 已经发了多少字节（用来在源缓冲区里定位） */
	ENUM_J1939_STATUS_CODES status = STATUS_SEND_OK;				/* 默认发送成功，中途出错会被覆盖 */
	switch (j1939->from_other_ecu_tp_cm.control_byte) {				/* 这里用“对方发来的控制字节”判断自己该走 BAM 还是 CTS 流程 */
	case CONTROL_BYTE_TP_CM_BAM:									/* 场景 A：本机广播发送（对方发来的是 BAM 宣告） */
		for (i = 1; i <= j1939->this_ecu_tp_cm.number_of_packages_being_transmitted; i++) {	/* 从第 1 包连发到最后一包 */
			package[0] = i; 																	/* Number of package */	/* 第 0 字节写包号 */
			for (j = 0; j < 7; j++) {
				if (bytes_sent < j1939->this_ecu_tp_cm.total_message_size_being_transmitted) {	/* 还有真实数据就拷 */
					package[j + 1] = j1939->this_ecu_tp_dt.data[bytes_sent++];					/* Data that we have collected */
				}
				else {
					package[j + 1] = 0xFF; 														/* Reserved */	/* 不够 7 字节的部分用 0xFF 填充 */
				}
			}

			/* Transmit message */
			CAN_Delay(100);																		/* Important CAN delay according to standard */	/* 标准要求 BAM 相邻两包间隔 50~200ms，这里取 100ms */
			status = CAN_Send_Message(ID, package);												/* 真正发出一包 */
			if (status != STATUS_SEND_OK) {														/* 硬件发送失败（总线忙/离线） */
				break;																			/* 立即停止，避免越界或重复 */
			}
		}
		break;
	case CONTROL_BYTE_TP_CM_CTS:									/* 场景 B：本机点对点发送（对方回了 CTS 允许我们发） */
		bytes_sent = (j1939->from_other_ecu_tp_cm.next_packet_number_transmitted - 1U) * 7U;	/* 起始包号换算成字节偏移，比如从第 4 包开始 → 偏移 21 */
		for (i = 0; i < j1939->from_other_ecu_tp_cm.number_of_packets_to_be_transmitted; i++) {	/* 按对方给的窗口发包（可能只批 1 包） */
			uint8_t sequence_number = j1939->from_other_ecu_tp_cm.next_packet_number_transmitted + i;	/* 当前要发的包号 */
			if (sequence_number > j1939->this_ecu_tp_cm.number_of_packages_being_transmitted) {	/* 超过总包数就停，别多发 */
				break;
			}

			package[0] = sequence_number;											/* Next number of package */
			for (j = 0; j < 7; j++) {
				if (bytes_sent < j1939->this_ecu_tp_cm.total_message_size_being_transmitted) {
					package[j + 1] = j1939->this_ecu_tp_dt.data[bytes_sent++];				/* Data that we have collected */
				}
				else {
					package[j + 1] = 0xFF;										/* Reserved */	/* 末包补 0xFF */
				}
			}

			/* Transmitt message */
			status = CAN_Send_Message(ID, package);												/* 发出这一包 */
			if (status != STATUS_SEND_OK) {
				break;																			/* 失败就停，等对方重新给 CTS */
			}
		}
		break;
	}

	return status;													/* 把最后一次发送的结果返回给调用者 */
}