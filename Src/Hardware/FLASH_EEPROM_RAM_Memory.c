/*
 * FLASH_EEPROM_RAM_Memory.c
 *
 *  Created on: 19 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM14/DM15/DM16 内存读写事务的"硬件执行端"】
 * 协议层（DM14.c）解析出"想读/想写哪块内存"，最后会调用这里的函数真正去访问 FLASH/EEPROM/RAM。
 * 本文件在 PC/无平台环境下只返回一行固定字符串，用于验证链路是否打通。
 *
 * 五个参数的进出关系（DM14 请求进来 → 处理后 → DM15 响应出去）：
 *   入参 number_of_requested_bytes（要读/写多少字节） → 出参改写为"实际允许的字节数"
 *   入参 command（操作类型：读/写/擦…）             → 出参改写为执行状态 STATUS_DM15_PROCEED / FAILED …
 *   入参 pointer + pointer_extension（内存地址）     → 出参保留，DM15 里作为 EDC 参数回给请求方
 *   入参 key（安全密钥/种子）                        → 出参保留，DM15 里作为 seed 回给请求方
 *   出参 raw_binary_data（实际数据缓冲区，读操作填数据，写操作取数据）
 *
 * 难点：这个函数是"收支同体"的 —— 同一批指针既读又写，所以要分清哪些是被改写回传的。
 */

#include "Hardware.h"						/* 平台宏、STATUS_DM15_* 状态码、其它硬件函数声明 */

/*
 * This function ask the hardware for memory access with pointers.
 * Those pointers are translated to DM15 memory responses after the function exist
 * DM14:						DM15:
 * number_of_requested_bytes -> number_of_allowed_bytes
 * command					 -> status
 * pointer					 -> EDC_parameter
 * pointer_extension		 -> EDCP_extention
 * key						 -> seed
 */
void FLASH_EEPROM_RAM_Memory(uint16_t *number_of_requested_bytes, uint8_t pointer_type, uint8_t *command, uint32_t *pointer, uint8_t *pointer_extension, uint16_t *key, uint8_t raw_binary_data[]){
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	/* Implement your memory handler function for the STM32 platform */	/* STM32：在这里调用 HAL_FLASH_xxx / EEPROM 驱动 */
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your memory handler function for the Arduino platform */	/* Arduino：EEPROM.read/write 或 SD 卡 */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your memory handler function for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your memory handler function for the AVR platform */
#else
	/* If no processor are used, use internal feedback for debugging */
	/* 无平台：直接往 raw_binary_data 里填字符串 "Look at "FLASH_EEPROM_RAM_Memory.c""，用来证明 DM14→DM15 通路是通的 */
	raw_binary_data[0] = 0x4C; /* L */
	raw_binary_data[1] = 0x6F; /* o */
	raw_binary_data[2] = 0x6F; /* o */
	raw_binary_data[3] = 0x6B; /* k */
	raw_binary_data[4] = 0x20; /*   */
	raw_binary_data[5] = 0x61; /* a */
	raw_binary_data[6] = 0x74; /* t */
	raw_binary_data[7] = 0x20; /*   */
	raw_binary_data[8] = 0x22; /* " */
	raw_binary_data[9] = 0x46; /* F */
	raw_binary_data[10] = 0x4C; /* L */
	raw_binary_data[11] = 0x41; /* A */
	raw_binary_data[12] = 0x53; /* S */
	raw_binary_data[13] = 0x48; /* H */
	raw_binary_data[14] = 0x5F; /* _ */
	raw_binary_data[15] = 0x45; /* E */
	raw_binary_data[16] = 0x45; /* E */
	raw_binary_data[17] = 0x50; /* P */
	raw_binary_data[18] = 0x52; /* R */
	raw_binary_data[19] = 0x4F; /* O */
	raw_binary_data[20] = 0x4D; /* M */
	raw_binary_data[21] = 0x5F; /* _ */
	raw_binary_data[22] = 0x52; /* R */
	raw_binary_data[23] = 0x41; /* A */
	raw_binary_data[24] = 0x4D; /* M */
	raw_binary_data[25] = 0x5F; /* _ */
	raw_binary_data[26] = 0x4D; /* M */
	raw_binary_data[27] = 0x65; /* e */
	raw_binary_data[28] = 0x6D; /* m */
	raw_binary_data[29] = 0x6F; /* o */
	raw_binary_data[30] = 0x72; /* r */
	raw_binary_data[31] = 0x79; /* y */
	raw_binary_data[32] = 0x2E; /* . */
	raw_binary_data[33] = 0x63; /* c */
	raw_binary_data[34] = 0x22; /* " */
	raw_binary_data[35] = 0x0; /* Null termination C-string */	/* C 字符串必须以 0 结尾 */
	*number_of_requested_bytes = 40;						/* 声称返回了 40 字节 */
	*command = STATUS_DM15_PROCEED;							/* 状态改成"继续/成功"，请求方看到这个才算通过 */
#endif
}