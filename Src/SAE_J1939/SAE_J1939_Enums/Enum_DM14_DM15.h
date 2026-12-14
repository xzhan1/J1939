/*
 * Enum_DM14_DM15.h
 *
 *  Created on: 8 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM14 / DM15 取值表 —— 通过 CAN 读写 ECU 内部 FLASH/EEPROM/RAM 的"指令字典"】
 * 一次完整的读/写事务：
 *   DM14（请求）→ DM15（响应，可能多次）→ DM16（结束）
 * DM14 的 data[0] 是 command（读/写/复位…），data[1] 是 pointer_type，data[2] 是 pointer_extension
 * （决定访问 FLASH 还是 EEPROM），data[3..5] 是指针（地址），data[6..7] 是 key（密钥/长度）。
 * DM15 的 data[1] 是 status，data[2] 是 EDCP extension，data[3] 是 EDC parameter（操作类型）。
 *
 * 记忆技巧：DM14 是"我要干什么"，DM15 是"我干得怎么样 + 数据"。
 */

#ifndef SAE_J1939_ENUMS_SAE_J1939_ENUM_DM14_DM15_H_
#define SAE_J1939_ENUMS_SAE_J1939_ENUM_DM14_DM15_H_

/* DM14 and DM15 enums */
typedef enum {
	/* Status */												/* 以下 4 个是 DM15 的 status（data[1]） */
	STATUS_DM15_PROCEED = 0x0U,									/* 0：继续，后面还有 DM15 数据要发 */
	STATUS_DM15_BUSY = 0x1U,									/* 1：忙，稍后再来 */
	STATUS_DM15_OPERATION_COMPLETED = 0x4U,						/* 4：操作成功完成 */
	STATUS_DM15_OPERATION_FAILED = 0x5U,						/* 5：操作失败 */
	/* EDCP extesion */											/* DM15 的 data[2]：数据段怎么解读 */
	EDCP_EXTENSION_ALL_EDC_PARAMETER_BEEN_SENT = 0x0U,			/* 0：本次数据包就是全部参数，后面没了 */
	EDCP_EXTENSION_CONCATENATE_FOLLOWING_DATA_HIGHER_ORDER = 0x2U,	/* 2：与后续数据拼接，本包在高位（类似"高 32 位在前"） */
	EDCP_EXTENSION_CONCATENATE_FOLLOWING_DATA_LOWER_ORDER = 0x3U,	/* 3：与后续数据拼接，本包在低位 */
	EDCP_EXTENSION_DATA_IN_EDC_PARAMETER_IS_ERROR_INDICATOR = 0x4U,	/* 4：数据段其实是错误码 */
	EDCP_EXTENSION_DATA_IN_EDC_PARAMETER_IS_ERROR_INDICATOR_SEED_IS_TIME_TO_COMPLETE = 0x7U,	/* 7：数据段是错误码，且 seed 字段表示剩余完成时间 */
	EDCP_EXTENSION_NOT_USED = 0xFFU,							/* 255：不使用该字段 */
	/* EDC parameter */											/* DM15 的 data[3]：实际执行了哪种内存操作 */
	EDC_PARAMETER_PROCESSING_ERASE_REQUEST = 0x10U,				/* 0x10：擦除请求 */
	EDC_PARAMETER_PROCESSING_READ_REQUEST = 0x11U,				/* 0x11：读请求 */
	EDC_PARAMETER_PROCESSING_WRITE_REQUEST = 0x12U,				/* 0x12：写请求 */
	EDC_PARAMETER_PROCESSING_STATUS_REQUEST = 0x13U,			/* 0x13：查询状态请求 */
	EDC_PARAMETER_PROCESSING_BOOT_LOAD_REQUEST = 0x16U,			/* 0x16：Bootloader 刷写请求 */
	EDC_PARAMETER_NOT_VERIFY_RAM_WRITE = 0x21U,					/* 0x21：写 RAM 但不校验 */
	EDC_PARAMETER_NOT_VERIFY_FLASH_WRITE = 0x22U,				/* 0x22：写 FLASH 但不校验 */
	EDC_PARAMETER_NOT_VERIFY_EEPROM_WRITE = 0x23U,				/* 0x23：写 EEPROM 但不校验 */
	EDC_PARAMETER_INVALID_KEY = 0x1003U,						/* 0x1003：密钥非法（放在 16 位响应字段里） */
	/* Seed */													/* DM15 里 seed 的含义由扩展字段决定 */
	SEED_NO_MORE_KEYS_NEED_FOR_THE_PROCESS = 0x0U,				/* 0：后面不需要再给密钥了 */
	SEED_USE_LONG_KEY = 0x1U,									/* 1：接下来用长密钥 */
	SEED_NO_KEY_USED = 0xFFFFU									/* 0xFFFF：本次不使用密钥 */
} ENUM_DM15_CODES;

typedef enum {
	/* Command */												/* DM14 的 data[0]：操作命令 */
	COMMAND_DM14_READ = 0x1U,									/* 1：读内存 */
	COMMAND_DM14_WRITE = 0x2U,									/* 2：写内存 */
	COMMAND_DM14_OPERATION_COMPLETED = 0x4U,					/* 4：事务成功结束 */
	COMMAND_DM14_OPERATION_FAILED = 0x5U,						/* 5：事务失败 */
	COMMAND_DM14_BOOT_LOAD = 0x6U,								/* 6：进入 Bootloader 刷写模式 */
	/* Pointer type */											/* DM14 的 data[1]：指针怎么组合 */
	POINTER_TYPE_JOIN_POINTER_WITH_POINTER_EXTENSION = 0x0U,	/* 0：pointer 与 pointer_extension 拼成完整地址 */
	POINTER_TYPE_POINTER_EXTENSION_IS_A_COMMAND = 0x1U,			/* 1：pointer_extension 不是地址的一部分，而是子命令 */
	/* Pointer extension */										/* DM14 的 data[2]：访问哪个存储区 */
	POINTER_EXTENSION_DM14_FLASH_ACCESS = 0x0U,					/* 0：FLASH */
	POINTER_EXTENSION_DM14_EEPROM_ACCESS = 0x1U,				/* 1：EEPROM */
	POINTER_EXTENSION_DM14_VARIABLE_ACCESS = 0x2U,				/* 2：变量/内存（RAM） */
	USER_KEY_LEVEL_DM14_NO_KEY_AVAILABLE = 0xFFFFU				/* 0xFFFF：当前没有可用密钥（安全等级不足） */
}ENUM_DM14_CODES;

#endif /* SAE_J1939_ENUMS_SAE_J1939_ENUM_DM14_DM15_H_ */