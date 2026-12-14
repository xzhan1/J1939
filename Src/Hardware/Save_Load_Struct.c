/*
 * Save_Load_Struct.c
 *
 *  Created on: 22 sep. 2021
 *      Author: Daniel Mårtensson
 *
 * 【断电保持】把整个 J1939 结构体（名字、地址、故障码等）按二进制存到存储介质，上电再读回来。
 * 调用点：Startup_ECU.c（读）和 Closedown_ECU.c（写）。
 * PC/无平台环境下就是一个 .bin 文件，方便调试时观察结构体布局。
 * 注意：这是"整块内存直接落盘"，所以结构体一旦改字段顺序，旧存档就读不对了 —— 升级时要考虑版本号。
 */

#include "Hardware.h"						/* 平台宏 */

/* Layers */
#include <stdio.h>							/* fopen/fwrite/fread，用于 PC 平台存文件 */

bool Save_Struct(uint8_t data[], uint32_t data_length, char file_name[]){	/* data 是结构体的字节视图，data_length 是 sizeof(J1939) */
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	/* Save it to SD card */
	if(STM32_PLC_SD_Mont_Card() != FR_OK){					/* 先挂载 SD 卡，失败就放弃 */
		return false;
	}
	STM32_PLC_SD_Create_File_With_Write(file_name);			/* 创建（或截断）文件 */
	STM32_PLC_SD_Write_Data(data, data_length);				/* 写数据 */
	STM32_PLC_SD_Close_File();								/* 关文件 */
	STM32_PLC_SD_Unmount_Card();							/* 卸载，保证数据真正落盘 */
	return true;
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your memory handler function for the Arduino platform */	/* Arduino：可写 EEPROM 或 SD */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your memory handler function for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your memory handler function for the AVR platform */
#else
	/* Write a file */
	FILE *file = NULL;										/* 文件句柄 */
	file = fopen(file_name, "wb");							/* "wb" = 二进制写，Windows 下必须加 b 否则会破坏 0x0A/0x0D */
	if (file == NULL) {										/* 打不开（路径不存在/没权限） */
		return false;
	}
	fwrite(data, 1, data_length, file);						/* 一次写完整个结构体 */
	fclose(file);											/* 必须关，否则缓冲区可能没落盘 */
	return true;
#endif
}

bool Load_Struct(uint8_t data[], uint32_t data_length, char file_name[]){
#if OPENSAE_J1939_TARGET_PLATFORM == STM32
	/* Load it from SD card */
	if(STM32_PLC_SD_Mont_Card() != FR_OK){					/* 挂载 SD 卡 */
		return false;
	}
	STM32_PLC_SD_Open_File_With_Read(file_name);			/* 打开文件读 */
	STM32_PLC_SD_Read_Data(data, data_length);				/* 读出固定字节数 */
	STM32_PLC_SD_Close_File();
	STM32_PLC_SD_Unmount_Card();
	return true;
#elif OPENSAE_J1939_TARGET_PLATFORM == ARDUINO
	/* Implement your memory handler function for the Arduino platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == PIC
	/* Implement your memory handler function for the PIC platform */
#elif OPENSAE_J1939_TARGET_PLATFORM == AVR
	/* Implement your memory handler function for the AVR platform */
#else
	/* Read a file */
	FILE *file = NULL;
	file = fopen(file_name, "rb");							/* 先尝试读 */
	if(file == NULL){										/* 文件不存在（第一次上电的常见情况） */
		file = fopen(file_name, "wb");						/* 那就创建一个空文件，避免下次还报错 */
		if (file == NULL) {
			return false;
		}
	}
	fread(data, 1, data_length, file);						/* 读出；空文件时会读不到任何字节，data 保持调用者给的初值 */
	fclose(file);
	return true;
#endif
}