/*
 * Hardware.h
 *
 *  Created on: 6 nov. 2021
 *      Author: Daniel Mårtensson
 *
 * 【硬件抽象层（移植接口）】协议栈本身不碰寄存器，所有和芯片/驱动相关的事情都收敛成下面这几个函数。
 * 你要把本库移植到自己的板子上（比如 RK3568 + SocketCAN、STM32 + bxCAN），只需要：
 *   1) 用 -DOPENSAE_J1939_TARGET_PLATFORM 指定平台宏（或者在下面直接改默认宏）
 *   2) 实现这 6 个函数，函数名和参数保持原样
 * 其余 SAE_J1939 目录下的代码一行都不用改，这就是“分层”的好处。
 */

#ifndef HARDWARE_HARDWARE_H_
#define HARDWARE_HARDWARE_H_

/* Select your target platform here */
#define NO_PLATFORM 0					/* 没有平台：所有发送函数都返回错误，只用来编译/跑纯逻辑测试 */
#define STM32 1							/* STM32 单片机（参考 Examples/Hardware/CAN_STM32.txt） */
#define ARDUINO 2						/* Arduino（MCP2515 等） */
#define PIC 3							/* Microchip PIC */
#define AVR 4							/* AVR 8 位机 */
#define QT_USB 5						/* PC + 周立功/PCAN 之类的 USB-CAN 盒（参考 CAN_Transmit_Receive.c） */
#define INTERNAL_CALLBACK 6				/* 用回调方式对接你自己已有的 CAN 驱动（推荐，最灵活） */
#define SOCKETCAN 7						/* Linux SocketCAN（can0 设备，RK3568 这类 Linux 平台常用） */
#ifndef OPENSAE_J1939_TARGET_PLATFORM
#define OPENSAE_J1939_TARGET_PLATFORM NO_PLATFORM		/* 默认不选平台；可在 CMake 里 -DOPENSAE_J1939_TARGET_PLATFORM=SOCKETCAN 覆盖 */
#endif

/* C Standard library */
#include "../Open_SAE_J1939/C89_Library.h"						/* 定长整型与 bool */

/* Enums */
#include "../SAE_J1939/SAE_J1939_Enums/Enum_DM14_DM15.h"		/* DM14/DM15 状态码 */
#include "../SAE_J1939/SAE_J1939_Enums/Enum_Send_Status.h"		/* 发送状态码 */

#ifdef __cplusplus
extern "C" {
#endif

ENUM_J1939_STATUS_CODES CAN_Send_Message(uint32_t ID, uint8_t data[]);		/* 发送一帧标准 8 字节扩展帧；返回 OK/ERROR/BUSY */
ENUM_J1939_STATUS_CODES CAN_Send_Request(uint32_t ID, uint8_t PGN[]);		/* 发送请求报文（DLC=3，有些驱动需要单独处理，所以单列一个函数） */
bool CAN_Read_Message(uint32_t *ID, uint8_t data[]);						/* 从接收队列取一帧：有新报文返回 true 并回填 ID/数据，否则 false */
uint8_t CAN_Get_Last_DLC(void);												/* 上一帧实际的数据长度（0~8），TP 末包判断要用 */
void CAN_Delay(uint8_t milliseconds);										/* 毫秒延时：BAM 发送要求包间 50~200ms，必须有它 */
void CAN_Set_Callback_Functions(void (*Callback_Function_Send_)(uint32_t, uint8_t, uint8_t[]), void (*Callback_Function_Read_)(uint32_t*, uint8_t[], bool*), void (*Callback_Function_Traffic_)(uint32_t, uint8_t, uint8_t[], bool), void (*Callback_Function_Delay_ms_)(uint8_t));	/* INTERNAL_CALLBACK 平台专用：把发送/接收/抓包/延时 4 个函数挂进来 */
void FLASH_EEPROM_RAM_Memory(uint16_t *number_of_requested_bytes, uint8_t pointer_type, uint8_t *command, uint32_t *pointer, uint8_t *pointer_extension, uint16_t *key, uint8_t raw_binary_data[]);	/* DM14 内存读写：真正去访问 FLASH/EEPROM/RAM，并可回写状态与数据 */
bool Save_Struct(uint8_t data[], uint32_t data_length, char file_name[]);	/* 断电保存：写一块字节到存储（SD 卡/EEPROM/文件） */
bool Load_Struct(uint8_t data[], uint32_t data_length, char file_name[]);	/* 上电恢复：从存储读一块字节 */

#ifdef __cplusplus
}
#endif

#endif /* HARDWARE_HARDWARE_H_ */