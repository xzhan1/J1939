/*
 * Closedown_ECU.c
 *
 *  Created on: 16 Juli. 2023
 *      Author: Daniel Mårtensson
 *
 * 【下电保存】把本机的“身份信息”写进非易失存储，下次上电由 Startup_ECU 读回来。
 * 只保存 Information_this_ECU 这一小块，因为整个 J1939 结构体有十几 KB，
 * 而真正需要“记住”的只有 NAME、地址、标识和 VIN。
 */

#include "Open_SAE_J1939.h"						/* 协议栈总头文件 */

 /* 各层头文件 */
#include "../Hardware/Hardware.h"				/* Save_Struct 声明（写 FLASH/EEPROM/SD 卡） */

/* 把本 ECU 的参数保存到 J1939 结构体里。若想让 ECU 启动时记住自己的 NAME、地址和各类标识，这个函数很有用。 */
bool Open_SAE_J1939_Closedown_ECU(J1939* j1939) {
	uint32_t ECU_information_length = sizeof(Information_this_ECU);		/* 要写入的字节数 */
	uint8_t ECU_information_data[sizeof(Information_this_ECU)];			/* 中转缓冲区，把结构体当成一段连续字节来看待 */
	memcpy(ECU_information_data, (uint8_t*)&j1939->information_this_ECU, ECU_information_length);	/* 取结构体首地址强转成字节指针，整块复制出来 */
	return Save_Struct(ECU_information_data, ECU_information_length, (char*)INFORMATION_THIS_ECU);	/* 写入名为 ECUINFO.TXT 的存储区；返回 false 表示写失败，上层应提示或重试 */
}