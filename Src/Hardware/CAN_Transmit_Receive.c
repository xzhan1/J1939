/*
 * CAN_Transmit_Receive.c
 *
 *  Created on: 11 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【硬件层主实现：按平台编译不同代码】整个文件全是条件编译（#if / #elif），
 * 编译时只有你选中的那个平台分支会进二进制，其它分支直接被预处理掉，不产生任何代码。
 *
 * 三个对外函数的分工：
 *   CAN_Send_Message  发 8 字节（普通帧）
 *   CAN_Send_Request  发 3 字节（请求帧，DLC 固定 3）
 *   CAN_Read_Message  取一帧；没有新报文就返回 false
 *
 * 没有选平台（NO_PLATFORM）时，用一套内存环形缓冲"自己发给自己"，
 * 这样在 PC 上不接硬件也能跑通逻辑、做单元测试。
 */

 /* Layer */
#include "Hardware.h"										/* 平台宏与函数声明 */

/* This is a call back function e.g listener, that will be called once SAE J1939 data is going to be sent */
static void (*Callback_Function_Send)(uint32_t, uint8_t, uint8_t[]) = NULL;			/* 发送回调：参数是 ID、长度、数据 */
static void (*Callback_Function_Read)(uint32_t*, uint8_t[], bool*) = NULL;			/* 接收回调：驱动把 ID/数据/有无新报文回填给协议栈 */
static void (*Callback_Function_Traffic)(uint32_t, uint8_t, uint8_t[], bool) = NULL;	/* 抓包回调：收到/发出每一帧都会通知你，调试神器 */
static void (*Callback_Function_Delay_ms)(uint8_t) = NULL;							/* 延时回调：没有系统延时函数时由用户提供 */

/* Platform independent library headers for CAN */
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
#include "main.h"											/* STM32 HAL 工程的主头文件，里面有 CAN_HandleTypeDef 等定义 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
															/* Arduino：留空，用户自己在下面分支里补实现 */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
															/* PIC：留空 */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
															/* AVR：留空 */
#elif OPENSAE_J1939_TARGET_PLATFORM == QT_USB
#include "CAN_to_USB/can_to_usb.h"							/* PC + USB-CAN 盒的驱动头文件 */
#elif OPENSAE_J1939_TARGET_PLATFORM == INTERNAL_CALLBACK
/* Nothing here because else statement should not be running */	/* 回调模式：不需要任何平台头文件 */
#elif OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
#include <unistd.h>											/* usleep 声明 */
#include "SocketCAN.h"										/* SocketCAN 收发的封装 */
#else
/* Internal fields */
static bool internal_new_message[256] = { false };			/* 256 个槽位的"有没有新报文"标志，循环使用 */
static uint8_t internal_data[256 * 8] = { 0 };				/* 256 帧 × 8 字节的数据区 */
static uint8_t internal_DLC[256] = { 0 };					/* 每帧的实际长度 */
static uint32_t internal_ID[256] = { 0 };					/* 每帧的 ID */
static uint8_t buffer_index_transmit = 0;					/* 发送写指针，0~255 循环 */
static uint8_t buffer_index_receive = 0;					/* 接收读指针，0~255 循环 */

/* Internal functions */
static ENUM_J1939_STATUS_CODES Internal_Transmit(uint32_t ID, uint8_t data[], uint8_t DLC) {
	internal_ID[buffer_index_transmit] = ID;				/* 存 ID */
	internal_DLC[buffer_index_transmit] = DLC;				/* 存长度 */
	uint8_t i;
	for (i = 0; i < 8; i++) {								/* 数据场固定按 8 字节对齐存放 */
		if (i < DLC) {
			internal_data[buffer_index_transmit * 8 + i] = data[i];		/* 有效字节照抄 */
		}
		else {
			internal_data[buffer_index_transmit * 8 + i] = 0x0;		/* 超出 DLC 的字节补 0，避免脏数据 */
		}
	}
	internal_new_message[buffer_index_transmit] = true;		/* 标记这个槽有数据可读 */
	buffer_index_transmit++;									/* When this is 256, then it will be come 0 again */	/* uint8_t 自增到 256 自动回绕成 0，形成环形缓冲 */
	return STATUS_SEND_OK;									/* 内存发送永远成功 */
}

static void Internal_Receive(uint32_t* ID, uint8_t data[], bool* is_new_message) {
	/* Do a quick check if we are going to read message that have no data */
	if (internal_new_message[buffer_index_receive] == false) {	/* 当前读位置没有数据 */
		*is_new_message = false;							/* 告诉调用者"没有新报文" */
		return;
	}

	*ID = internal_ID[buffer_index_receive];				/* 取出 ID */
	uint8_t i;
	for (i = 0; i < 8; i++) {
		if (i < internal_DLC[buffer_index_receive]) {
			data[i] = internal_data[buffer_index_receive * 8 + i];	/* 只拷贝有效字节 */
		}
	}
	*is_new_message = internal_new_message[buffer_index_receive];	/* 标记有新报文 */
	/* Reset */
	internal_new_message[buffer_index_receive] = false;		/* 读走即消费，避免重复处理 */
	internal_DLC[buffer_index_receive] = 0;					/* 长度清零 */
	buffer_index_receive++;									/* When this is 256, then it will be come 0 again */	/* 读指针前进，256 自动回绕 */
}
#endif

ENUM_J1939_STATUS_CODES CAN_Send_Message(uint32_t ID, uint8_t data[]) {
	ENUM_J1939_STATUS_CODES status = STATUS_SEND_BUSY;		/* 默认值"忙"，任何分支都会覆盖它 */
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	CAN_TxHeaderTypeDef TxHeader;							/* STM32 HAL 的发送帧头结构体 */
	TxHeader.DLC = 8;											/* Here we are sending 8 bytes */	/* 普通帧固定 8 字节 */
	TxHeader.RTR = CAN_RTR_DATA;								/* Data frame */	/* 数据帧（不是远程帧） */
	TxHeader.IDE = CAN_ID_EXT;									/* We want to send an extended ID */	/* 用 29 位扩展帧，J1939 必须 */
	TxHeader.TransmitGlobalTime = DISABLE;					/* 不打时间戳 */
	TxHeader.ExtId = ID;									/* 填入 29 位 ID */
	TxHeader.StdId = 0x00; 										/* Not used */	/* 扩展帧下标准 ID 不用 */
	status = STM32_PLC_CAN_Transmit(data, &TxHeader);		/* 调用板级封装真正发送 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your CAN send 8 bytes message function for the Arduino platform */	/* 在 Arduino 上请在这里实现 8 字节发送 */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your CAN send 8 bytes message function for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your CAN send 8 bytes message function for the AVR platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == QT_USB
	status = QT_USB_Transmit(ID, data, 8);					/* 通过 USB-CAN 盒发出 8 字节 */
#elif OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
  status = socketcan_transmit(ID, data, 8);					/* Linux 上用 write() 写 can0 设备 */
#elif OPENSAE_J1939_TARGET_PLATFORM == INTERNAL_CALLBACK
	/* Call our callback function */
	Callback_Function_Send(ID, 8, data);					/* 把这一帧交给用户自己的 CAN 驱动 */
	status = STATUS_SEND_OK;								/* 回调不返回状态，这里假定成功 */
#else
	/* If no processor are used, use internal feedback for debugging */
	status = Internal_Transmit(ID, data, 8);				/* 无硬件：写进内存缓冲，自己发自己收 */
#endif

	/* Display traffic */
	if (Callback_Function_Traffic != NULL) {				/* 注册了抓包回调就先通知它 */
		Callback_Function_Traffic(ID, 8, data, true); /* ID, 8 bytes of data, data array, TX = true */	/* 最后一个参数 true 表示"发送方向" */
	}

	return status;											/* 把硬件结果原样返回给协议栈 */
}

/* Send a PGN request
 * PGN: 0x00EA00 (59904)
 */
ENUM_J1939_STATUS_CODES CAN_Send_Request(uint32_t ID, uint8_t PGN[]) {
	ENUM_J1939_STATUS_CODES status = STATUS_SEND_BUSY;		/* 默认"忙" */
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	CAN_TxHeaderTypeDef TxHeader;
	TxHeader.DLC = 3;											/* Here we are only sending 3 bytes */	/* 请求帧只有 3 字节 PGN，DLC 必须写 3 */
	TxHeader.RTR = CAN_RTR_DATA;								/* Data frame */
	TxHeader.IDE = CAN_ID_EXT;									/* We want to send an extended ID */
	TxHeader.TransmitGlobalTime = DISABLE;
	TxHeader.ExtId = ID;
	TxHeader.StdId = 0x00; 										/* Not used */
	status = STM32_PLC_CAN_Transmit(PGN, &TxHeader);		/* 发 3 字节 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your CAN send 3 bytes message function for the Arduino platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your CAN send 3 bytes message function for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your CAN send 3 bytes message function for the AVR platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == QT_USB
	status = QT_USB_Transmit(ID, PGN, 3);                       /* PGN is always 3 bytes */	/* 长度写死 3 */
#elif OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
  status = socketcan_transmit(ID, PGN, 3);					/* SocketCAN 发送 3 字节 */
#elif OPENSAE_J1939_TARGET_PLATFORM == INTERNAL_CALLBACK
	/* Call our callback function */
	Callback_Function_Send(ID, 3, PGN);						/* 交给用户的驱动 */
	status = STATUS_SEND_OK;
#else
	/* If no processor are used, use internal feedback for debugging */
	status = Internal_Transmit(ID, PGN, 3);					/* 写进内存缓冲 */
#endif

	/* Display traffic */
	if (Callback_Function_Traffic != NULL) {				/* 抓包回调 */
		Callback_Function_Traffic(ID, 3, PGN, true); /* ID, 3 bytes of data, PGN array, TX = true */
	}

	return status;
}

/* Read the current CAN-bus message. Returning false if the message has been read before, else true */
bool CAN_Read_Message(uint32_t* ID, uint8_t data[]) {
	bool is_new_message = false;							/* 默认"没有新报文" */
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	STM32_PLC_CAN_Get_ID_Data(ID, data, &is_new_message);	/* 板级函数：从 HAL 的接收 FIFO 取一帧 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your CAN function to get ID, data[] and the flag is_new_message here for the Arduino platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your CAN function to get ID, data[] and the flag is_new_message here for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your CAN function to get ID, data[] and the flag is_new_message here for the AVR platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == QT_USB
	QT_USB_Get_ID_Data(ID, data, &is_new_message);			/* USB-CAN 盒取帧 */
#elif OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
  socketcan_receive(ID, data, &is_new_message);				/* Linux SocketCAN 取帧（非阻塞读） */
#elif OPENSAE_J1939_TARGET_PLATFORM == INTERNAL_CALLBACK
	Callback_Function_Read(ID, data, &is_new_message);		/* 由用户驱动回填 */
#else
	/* If no processor are used, use internal feedback for debugging */
	Internal_Receive(ID, data, &is_new_message);			/* 从内存缓冲取帧 */
#endif

	/* Display traffic */
	if (Callback_Function_Traffic != NULL && is_new_message) {	/* 只有真收到才回调，避免刷屏 */
		Callback_Function_Traffic(*ID, 8, data, false); /* ID, 8 bytes of data, data array, TX = false */	/* false 表示"接收方向" */
	}

	return is_new_message;									/* 告诉上层这一轮有没有报文 */
}

/* DLC of the most recently received frame, for transports that expose it.
 * Platforms without DLC reporting keep the historical 8-byte assumption. */
uint8_t CAN_Get_Last_DLC(void) {
#if OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
	return socketcan_get_last_dlc();						/* SocketCAN 能拿到真实 DLC，TP 末包要靠它判断 */
#else
	return 8;												/* 其它平台一律当 8 字节，简化处理 */
#endif
}

void CAN_Set_Callback_Functions(void (*Callback_Function_Send_)(uint32_t, uint8_t, uint8_t[]),	/* 用户的发送函数 */
	void (*Callback_Function_Read_)(uint32_t*, uint8_t[], bool*),								/* 用户的接收函数 */
	void (*Callback_Function_Traffic_)(uint32_t, uint8_t, uint8_t[], bool),						/* 用户的抓包函数 */
	void (*Callback_Function_Delay_ms_)(uint8_t)												/* 用户的延时函数 */
) {
	Callback_Function_Send = Callback_Function_Send_;		/* 逐个保存函数指针 */
	Callback_Function_Read = Callback_Function_Read_;
	Callback_Function_Traffic = Callback_Function_Traffic_;
	Callback_Function_Delay_ms = Callback_Function_Delay_ms_;
}

void CAN_Delay(uint8_t milliseconds) {
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
															/* STM32 一般用 HAL_Delay(ms)，需要你自己补一行 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
															/* Arduino 用 delay(ms) */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
															/* PIC 用 __delay_ms(ms) */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
															/* AVR 用 _delay_ms(ms) */
#elif OPENSAE_J1939_TARGET_PLATFORM == QT_USB
															/* Qt 用 QThread::msleep(ms) */
#elif OPENSAE_J1939_TARGET_PLATFORM == INTERNAL_CALLBACK
	Callback_Function_Delay_ms(milliseconds);				/* 回调模式：调用用户提供的延时 */

#elif OPENSAE_J1939_TARGET_PLATFORM == SOCKETCAN
  usleep(milliseconds*1000);								/* usleep 单位是微秒，所以乘 1000 */

#else
	/* Nothing */											/* 无硬件平台：直接不延时，测试跑得更快 */
#endif
}