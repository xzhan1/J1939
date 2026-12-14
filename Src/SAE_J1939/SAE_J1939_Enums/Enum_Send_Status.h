/*
 * Enum_Send_Status.h
 *
 *  Created on: 15 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【发送状态码】几乎所有 CAN_Send_xxx / 应用层 Send_xxx 函数都返回它。
 * 移植时注意：STM32 HAL 返回 HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT 的数值
 * 恰好与本枚举 0/1/2/3 对齐，所以作者直接强转，省了映射表 —— 换平台时要自己写映射。
 */

#ifndef SAE_J1939_ENUMS_SAE_J1939_ENUM_SEND_STATUS_H_
#define SAE_J1939_ENUMS_SAE_J1939_ENUM_SEND_STATUS_H_

/* 发送结果枚举 */
typedef enum {
	STATUS_SEND_OK = 0x00U,			/* 0：已成功交给驱动（不代表对端收到了） */
	STATUS_SEND_ERROR = 0x01U,		/* 1：出错（总线关闭、帧格式非法等） */
	STATUS_SEND_BUSY = 0x02U,		/* 2：邮箱/发送队列满，稍后重试 */
	STATUS_SEND_TIMEOUT = 0x03U		/* 3：等待发送完成超时 */
} ENUM_J1939_STATUS_CODES;

#endif /* 头文件保护宏 SAE_J1939_ENUMS_SAE_J1939_ENUM_SEND_STATUS_H_ */