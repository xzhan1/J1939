/*
 * Acknowledgement.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【应答 ACK，PGN 0xE800】这是 J1939 的“正式回执”：别人请求你一组数据，你要么真把数据发过去，
 * 要么发一帧 ACK 告诉对方“这组数据我没有 / 我现在忙 / 你不能读”。
 * 注意：ACK 只管“请求是否被受理”，不装业务数据本身。
 *
 * 数据场 8 字节布局：
 *   data[0]   控制字节：0=接受 1=拒绝 2=暂不能响应 3=拒绝访问 …
 *   data[1]   组功能值：说明控制字节的原因（超时、地址不支持、PGN 不支持…）
 *   data[2~3] 保留，固定 0xFF
 *   data[4]   被应答方的地址（也就是请求的发起者）
 *   data[5~7] 被请求的 PGN，低字节在前（小端）
 */

#include "Transport_Layer.h"					/* 传输层头文件（含 Structs、枚举、硬件接口） */

/*
 * Store acknowledgement information from other ECU about PGN request to other ECU
 * PGN: 0x00E800 (59392)
 */
void SAE_J1939_Read_Acknowledgement(J1939 *j1939, uint8_t SA, uint8_t data[]) {
	j1939->from_other_ecu_acknowledgement.control_byte = data[0];						/* 第 0 字节：控制字节，判断对方是接受(0)还是拒绝(1) */
	j1939->from_other_ecu_acknowledgement.group_function_value = data[1];				/* The cause of the control byte */	/* 第 1 字节：为什么是这个结果 */
	j1939->from_other_ecu_acknowledgement.address = data[4]; 							/* The source address from the ECU */	/* 第 4 字节：这条应答是回给谁的 */
	j1939->from_other_ecu_acknowledgement.PGN_of_requested_info = (data[7] << 16) | (data[6] << 8) | data[5];	/* 第 5~7 字节按小端拼成 24 位 PGN，注意移位顺序是 7→16、6→8、5 */
	j1939->from_other_ecu_acknowledgement.from_ecu_address = SA;						/* From where came the message */	/* 记录源地址，多 ECU 系统里用于区分是谁回的 */
}

/*
 * Send back a acknowledgement to other ECU about the their PGN request
 * PGN: 0x00E800 (59392)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Acknowledgement(J1939 *j1939, uint8_t DA, uint8_t control_byte, uint8_t group_function_value, uint32_t PGN_of_requested_info) {
	uint32_t ID = (0x18E8 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 拼 29 位 ID：0x18 = 优先级 6；0xE8 = PF(PGN 0xE800)；DA 放在 PS 位置；最后是本机源地址 */
	uint8_t data[8];																	/* ACK 固定 8 字节数据场 */
	data[0] = control_byte;																/* 第 0 字节：告诉对方结论（接受/拒绝/忙…） */
	data[1] = group_function_value;														/* The cause of the control byte */	/* 第 1 字节：给出原因 */
	data[2] = 0xFF;																		/* Reserved */	/* 保留字节按标准填 0xFF */
	data[3] = 0xFF;																		/* Reserved */	/* 保留字节按标准填 0xFF */
	data[4] = j1939->information_this_ECU.this_ECU_address;													/* This source address */	/* 第 4 字节：被应答方地址，标准里填“请求者”，这里作者填了本机地址，属于简化实现 */
	data[5] = PGN_of_requested_info;													/* PGN 最低字节 */
	data[6] = PGN_of_requested_info >> 8;												/* PGN 中间字节 */
	data[7] = PGN_of_requested_info >> 16;												/* PGN 高字节（只有低 8 位有效） */
	return CAN_Send_Message(ID, data);													/* 交给硬件层真正发出，返回值直接透传给调用者 */
}