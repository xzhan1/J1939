/*
 * Enum_Group_Function_Value.h
 *
 *  Created on: 15 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【组功能值（ACK 报文 data[0]）】
 * 与 Enum_Control_Byte.h 里的 CONTROL_BYTE_ACKNOWLEDGEMENT_* 容易混，区别在于使用场合：
 *   - Control Byte 版本：用在"请求某个 PGN 数据"的应答里（0/1/2/3）
 *   - Group Function Value 版本：用在"连接管理/资源类"的应答里（0/1/2/3/255），语义更偏"能力不足"
 * 抓到 ACK 报文时先看是应答哪个 PGN，再决定查哪张表。
 */

#ifndef SAE_J1939_ENUMS_SAE_J1939_ENUM_GROUP_FUNCTION_VALUE_H_
#define SAE_J1939_ENUMS_SAE_J1939_ENUM_GROUP_FUNCTION_VALUE_H_

/* Enums for the acknowledgements */
typedef enum {
	GROUP_FUNCTION_VALUE_NORMAL = 0x0U,										/* 0：正常，请求被接受 */
	GROUP_FUNCTION_VALUE_CANNOT_MAINTAIN_ANOTHER_CONNECTION = 0x1U,			/* 1：无法再维持一个连接（会话数已满） */
	GROUP_FUNCTION_VALUE_LACKING_NECESSARY_RESOURCES = 0x2U,				/* 2：缺少必要资源（内存/缓冲） */
	GROUP_FUNCTION_VALUE_ABORT_TIME_OUT = 0x3U,								/* 3：因超时中止 */
	GROUP_FUNCTION_VALUE_NO_CAUSE = 0xFFU									/* 255：没有具体原因 */
} ENUM_GROUP_FUNCTION_VALUE_CODES;

#endif /* SAE_J1939_ENUMS_SAE_J1939_ENUM_GROUP_FUNCTION_VALUE_H_ */