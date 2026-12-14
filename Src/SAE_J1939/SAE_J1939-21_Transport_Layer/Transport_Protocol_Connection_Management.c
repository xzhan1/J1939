/*
 * Transport_Protocol_Connection_Management.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【TP.CM 连接管理，PGN 0xEC00】多帧传输的“总控台”，只有 5 种控制字节：
 *   16 (0x10) RTS      发送方 → 接收方：我想发 N 包，共 M 字节，你同意吗？
 *   17 (0x11) CTS      接收方 → 发送方：允许你从第 X 包开始连发 K 包
 *   32 (0x20) BAM      发送方 → 全网：我要广播一条大数据，大家准备好（不需要应答）
 *   19 (0x13) EOM_ACK  接收方 → 发送方：全部收齐了，本次传输结束
 *   255(0xFF) ABORT    任意一方 → 对方：传输中止，原因见 data[1]
 *
 * 数据场布局（随控制字节变化）：
 *   字节1 data[0]     控制字节
 *   字节2 data[1]     总字节数低 / CTS 的允许包数 / EOM 的已收字节低 / ABORT 原因
 *   字节3 data[2]     总字节数高 / CTS 的起始包号 / EOM 的已收字节高 / ABORT 发送方
 *   字节4 data[3]     总包数 / EOM 的已收包数
 *   字节5 data[4]     最大可连发包数（RTS 时为 1）
 *   字节6~8 data[5~7] 被传输的 PGN，小端 24 位
 */

#include "Transport_Layer.h"										/* 传输层头文件 */
#include "SAE_J1939/SAE_J1939_Enums/Enum_Abort_Sender.h"			/* ORIGINATOR / RESPONDER：谁发起的中止 */

/*
 * Store information about sequence data packages from other ECU who are going to send to this ECU
 * PGN: 0x00EC00 (60416)
 */
void SAE_J1939_Read_Transport_Protocol_Connection_Management(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	/* Read the control byte */
	j1939->from_other_ecu_tp_cm.control_byte = data[0];				/* 字节 1：本次是哪一种控制帧 */

	/* PGN */
	j1939->from_other_ecu_tp_cm.PGN_of_the_packeted_message = (data[7] << 16) | (data[6] << 8) | data[5];	/* 字节 6~8：这些包拼起来属于哪个 PGN */

	/* Source address */
	j1939->from_other_ecu_tp_cm.from_ecu_address = SA;				/* 谁发起的这次传输，后面回 CTS/EOM 就发给它 */

	/* A connection management BAM/RTS must announce a message that fits the
	 * receive buffer used by TP_DT (J1939-21 caps this at 1785 bytes). */
	if ((data[0] == CONTROL_BYTE_TP_CM_RTS || data[0] == CONTROL_BYTE_TP_CM_BAM) &&	/* 只校验“要开始一次传输”的两类帧 */
			(((data[2] << 8) | data[1]) > MAX_TP_DT || data[3] == 0)) {				/* 总字节数超过缓冲区 1785，或包数为 0（非法） */
		j1939->from_other_ecu_tp_cm.control_byte = 0;				/* 把这帧标记成无效，上层就不会处理它，防止缓冲区溢出 */
		return;														/* 直接返回，不做后续状态推进 */
	}

	/* Check the control byte */
	switch (data[0]) {
		case CONTROL_BYTE_TP_CM_RTS:									/* 16：对方请求点对点发送大数据 */
			/* Set the RTS values */
			j1939->from_other_ecu_tp_cm.total_message_size_being_transmitted = (data[2] << 8) | data[1];	/* 记下总字节数（高字节在后 → 小端拼） */
			j1939->from_other_ecu_tp_cm.number_of_packages_being_transmitted = data[3];					/* 记下总包数 */

			/* Send CTS */
			j1939->this_ecu_tp_cm.control_byte = CONTROL_BYTE_TP_CM_CTS;					/* 本机要回一帧 CTS，表示“可以发” */
			j1939->this_ecu_tp_cm.number_of_packets_to_be_transmitted = 1;					/* 窗口取 1：一包一包收，最稳妥（一次可发 1~255 包） */
			j1939->this_ecu_tp_cm.next_packet_number_transmitted = 1;						/* 从第 1 包开始 */
			j1939->this_ecu_tp_cm.PGN_of_the_packeted_message = (data[7] << 16) | (data[6] << 8) | data[5];	/* CTS 里也要带上 PGN，让对方确认是哪条消息 */
			SAE_J1939_Send_Transport_Protocol_Connection_Management(j1939, SA);				/* 立刻把 CTS 发给发起方 */
			break;
		case CONTROL_BYTE_TP_CM_CTS:									/* 17：本机当发送方，对方允许我们发 */
			j1939->from_other_ecu_tp_cm.number_of_packets_to_be_transmitted = data[1];		/* 对方允许这一轮连发几包 */
			j1939->from_other_ecu_tp_cm.next_packet_number_transmitted = data[2];			/* 从第几包开始发 */
			SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, SA);						/* 马上按窗口把 TP.DT 数据包发出去 */
			break;
		case CONTROL_BYTE_TP_CM_BAM:									/* 32：对方要广播大数据，不需要我们应答 */
			j1939->from_other_ecu_tp_cm.total_message_size_being_transmitted = (data[2] << 8) | data[1];	/* 记下总字节数 */
			j1939->from_other_ecu_tp_cm.number_of_packages_being_transmitted = data[3];					/* 记下总包数 */
			j1939->this_ecu_tp_cm.next_packet_number_transmitted = 1; /* First BAM packet expected */	/* 广播没有协商过程，直接期待第 1 包 */
			SAE_J1939_Send_Transport_Protocol_Data_Transfer(j1939, SA);						/* 进入接收路径，准备贴数据 */
			break;
		case CONTROL_BYTE_TP_CM_EndOfMsgACK:							/* 19：对方确认收完了 */
			j1939->from_other_ecu_tp_cm.total_number_of_bytes_received = (data[2] << 8) | data[1];	/* 对方实际收到多少字节 */
			j1939->from_other_ecu_tp_cm.total_number_of_packages_received = data[3];		/* 对方实际收到多少包 */
			/* End of transmission, reset the SN array */
			for (int i = 0; i < 256; i++) {													/* 传输结束，清空“已收包号”表 */
				j1939->this_ecu_tp_cm.previous_sequence_numbers[i] = false;					/* 全部复位成 false，下次传输重新计数 */
			}
			break;
		case CONTROL_BYTE_TP_CM_ABORT:									/* 255：传输被中止 */
			j1939->from_other_ecu_tp_cm.connecting_abort_reason = data[1];					/* 中止原因码（如 1=资源忙 2=超时 3=数据错误） */
			j1939->from_other_ecu_tp_cm.connecting_abort_sender = data[2];					/* 谁发起的中止 */
	}
}

/*
 * Send information to other ECU about how much sequence data packages this ECU is going to send to other ECU
 * PGN: 0x00EC00 (60416)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Transport_Protocol_Connection_Management(J1939 *j1939, uint8_t DA) {
	uint32_t ID = (0x1CEC << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 0x1C=优先级 7（TP 报文固定用最低优先级），0xEC=PF；DA 放 PS；末字节是本机地址 */
	uint8_t data[8] = { 0 };										/* 8 字节数据场，先全部清零 */

	/* Read the control byte */
	data[0] = j1939->this_ecu_tp_cm.control_byte;					/* 字节 1：要发哪一种控制帧，由调用者事先填好 */

	/* Check the control byte */
	switch (data[0]) {
		case CONTROL_BYTE_TP_CM_RTS:								/* 要发“请求发送” */
			data[1] = j1939->this_ecu_tp_cm.total_message_size_being_transmitted;			/* 总字节数低字节 */
			data[2] = j1939->this_ecu_tp_cm.total_message_size_being_transmitted >> 8;		/* 总字节数高字节 */
			data[3] = j1939->this_ecu_tp_cm.number_of_packages_being_transmitted;			/* 一共几包 */
			data[4] = 0x01; 															/* Max number of packages to be transmitted at once */	/* 期望对方一次只批 1 包 */
			break;
		case CONTROL_BYTE_TP_CM_CTS:								/* 要发“允许发送” */
			data[1] = j1939->this_ecu_tp_cm.number_of_packets_to_be_transmitted;			/* 这一轮允许发几包 */
			data[2] = j1939->this_ecu_tp_cm.next_packet_number_transmitted;					/* 从第几包开始 */
			data[3] = 0xFF; 															/* Reserved */
			data[4] = 0xFF; 															/* Reserved */
			break;
		case CONTROL_BYTE_TP_CM_BAM:								/* 要发“广播宣告” */
			data[1] = j1939->this_ecu_tp_cm.total_message_size_being_transmitted;			/* 总字节数低字节 */
			data[2] = j1939->this_ecu_tp_cm.total_message_size_being_transmitted >> 8;		/* 总字节数高字节 */
			data[3] = j1939->this_ecu_tp_cm.number_of_packages_being_transmitted;			/* 一共几包 */
			data[4] = 0xFF; 															/* Reserved */
			break;
		case CONTROL_BYTE_TP_CM_EndOfMsgACK:						/* 要发“传输结束确认” */
			/* End of transmission, reset the SN array */
			for (int i = 0; i < 256; i++) {													/* 本机作为接收方，收完了也清空包号表 */
				j1939->this_ecu_tp_cm.previous_sequence_numbers[i] = false;
			}
			data[1] = j1939->this_ecu_tp_cm.total_number_of_bytes_received;					/* 已收字节数低字节 */
			data[2] = j1939->this_ecu_tp_cm.total_number_of_bytes_received >> 8;			/* 已收字节数高字节 */
			data[3] = j1939->this_ecu_tp_cm.total_number_of_packages_received;				/* 已收包数 */
			data[4] = 0xFF; 															/* Reserved */
			break;
		case CONTROL_BYTE_TP_CM_ABORT:								/* 要发“中止” */
			data[1] = j1939->this_ecu_tp_cm.connecting_abort_reason;						/* 中止原因 */
			/*
				J1939-21 specifies that Byte 3 is divided as such:
					Bits 1-2: 	00b = abort sent from the Controller Application that sent the RTS (Originator)
								01b = abort sent from the Controller Application that sent the CTS (Responder)
								10b = Reserved by SAE
								11b = Not specified/Not supported
					Bits 3-8: Reserved, must be set to 1.
				This produces:	11111100b = 0xFC for aborts generated by an originator
								11111101b = 0xFD for aborts generated by a responder
			*/
			/* 翻译：字节 3 的低 2 位表示“谁发起的中止”，高 6 位固定填 1。
			   低 2 位=00 → 发起方(RTS 发送者)中止 → 0xFC；低 2 位=01 → 应答方(CTS 发送者)中止 → 0xFD */
			if (j1939->this_ecu_tp_cm.connecting_abort_sender != RESPONDER) {				/* 不是应答方发起的，就归到发起方 */
				data[2] = 0xFC; /* Originator causes the abort */							/* 我自己(发起方)中止的 */
			} else {
				data[2] = 0xFD; /* Responder causes the abort */							/* 我作为应答方中止的 */
			}
			data[3] = 0xFF;																/* Reserved */
			data[4] = 0xFF;																/* Reserved */
			break;
	}
	
	/* PGN */
	data[5] = j1939->this_ecu_tp_cm.PGN_of_the_packeted_message;					/* 被传输 PGN 的低字节 */
	data[6] = j1939->this_ecu_tp_cm.PGN_of_the_packeted_message >> 8;				/* 中字节 */
	data[7] = j1939->this_ecu_tp_cm.PGN_of_the_packeted_message >> 16;				/* 高字节 */

	return CAN_Send_Message(ID, data);												/* 交给硬件层发送 */
}