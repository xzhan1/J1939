/*
 * Enum_Control_Byte.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【控制字节枚举】
 * J1939 里好几个报文的第 1 字节（data[0]）是"控制字节"，用来区分同一个 PGN 下的不同子类型。
 * 分两大类：
 *   1) TP.CM（连接管理，PGN 0x00EC00）：RTS / CTS / EOM_ACK / BAM / ABORT，控制多帧传输的握手
 *   2) ACK（应答，PGN 0x00E800）：告诉对方"你请求的 PGN 我支持/不支持/不给/忙"
 */

#ifndef SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_CONTROL_BYTE_H_
#define SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_CONTROL_BYTE_H_

/* Control bytes enums */
typedef enum {
	CONTROL_BYTE_TP_CM_ABORT = 0xFFU,						/* 255：中止连接（任一方都可发，原因见 Enum_Abort_Reason.h） */
	CONTROL_BYTE_TP_CM_BAM = 0x20U,							/* 32：广播公告，一对多发送，不需要 CTS 应答 */
	CONTROL_BYTE_TP_CM_EndOfMsgACK = 0x13U,					/* 19：确认收到全部数据（含总字节数+总包数，便于发送方核对） */
	CONTROL_BYTE_TP_CM_CTS = 0x11U,							/* 17：接收方给发送方的"通行证"，告诉它可以发几包、从第几包开始 */
	CONTROL_BYTE_TP_CM_RTS = 0x10U,							/* 16：请求发送，点对点多帧的第一步（含总字节数+总包数+最大包数） */
	CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_SUPPORTED = 0x0U,		/* 0：请求的 PGN 我支持，数据随后（或已单独）发出 */
	CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_NOT_SUPPORTED = 0x1U,	/* 1：不支持这个 PGN */
	CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_ACCESS_DENIED = 0x2U,	/* 2：支持但不给你访问（权限/安全限制） */
	CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_BUSY = 0x3U			/* 3：现在忙，稍后再试 */
	/* Add more control bytes here */						/* 需要扩展就加在这里 */
}ENUM_CONTROL_BYTES_CODES;

#endif /* SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_CONTROL_BYTE_H_ */