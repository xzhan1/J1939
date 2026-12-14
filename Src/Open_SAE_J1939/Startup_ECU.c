/*
 * Startup_ECU.c
 *
 *  Created on: 25 sep. 2021
 *      Author: Daniel Mårtensson
 *
 * 【上电初始化流程】真实 ECU 上电后必须按 J1939-81 的规矩来：
 *   1) 从非易失存储里读回上次的 NAME、地址、标识（这样每次上电地址不变，别的 ECU 不会认错人）
 *   2) 把 NAME + 地址广播出去（地址声明 Address Claimed）
 *   3) 再向全网请求一遍，收集别人的地址（建立地址表）
 * 这个函数就是把这三步串起来，上电时调用一次即可。
 */

#include "Open_SAE_J1939.h"						/* 协议栈总头文件，本文件里所有函数原型都来自它 */

/* Layers */
#include "../Hardware/Hardware.h"				/* Load_Struct 声明在硬件层，负责从 FLASH/EEPROM/SD 卡读数据 */

/* Load our ECU parameters into J1939 structure. Very useful if you want your ECU remember its NAME + address + identifications at startup. */
bool Open_SAE_J1939_Startup_ECU(J1939* j1939) {
	uint32_t ECU_information_length = sizeof(Information_this_ECU);		/* 要读回的数据块大小，等于结构体的字节数（编译期常量，运行期取） */
	uint8_t ECU_information_data[sizeof(Information_this_ECU)];			/* 中转缓冲区：先把字节读到这里，再整体拷进结构体，避免直接对结构体做存储访问 */
	memset(ECU_information_data, 0, ECU_information_length);			/* 清零，防止存储里读到的长度不足时残留脏数据 */
	if(!Load_Struct(ECU_information_data, ECU_information_length, (char*)INFORMATION_THIS_ECU)){	/* 从名为 ECUINFO.TXT 的存储区读；返回 false 说明文件不存在或校验失败 */
		return false; /* Problems occurs */									/* 读失败直接返回，让上层决定是用默认值还是报警 */
	}
	memcpy(&j1939->information_this_ECU, (Information_this_ECU*)ECU_information_data, ECU_information_length);	/* 字节流按结构体布局原样还原（要求保存和读取用同一个编译器和同样的对齐方式） */

	/* If we are going to send and receive the ECU identification and component identification, we need to specify the size of them */
	j1939->information_this_ECU.this_vehicle_identification.length_of_vin = MAX_VEHICLE_IDENTIFICATION;	/* 告诉协议栈：VIN 字段按 17 字节处理 */
	j1939->information_this_ECU.this_identifications.ecu_identification.length_of_each_field = MAX_IDENTIFICATION;	/* 本机 ECU 标识每个子字段 30 字节 */
	j1939->information_this_ECU.this_identifications.component_identification.length_of_each_field = MAX_IDENTIFICATION;	/* 本机部件标识每个子字段 30 字节 */
	j1939->from_other_ecu_identifications.ecu_identification.length_of_each_field = MAX_IDENTIFICATION;	/* 接收侧也要设，否则解析别人发来的数据时不知道如何切分字段 */
	j1939->from_other_ecu_identifications.component_identification.length_of_each_field = MAX_IDENTIFICATION;	/* 同上，接收部件标识 */

	/* If we are going to send and receive Proprietary, we need to specify the size of them */
	j1939->this_proprietary.proprietary_A.total_bytes = MAX_PROPRIETARY_A;				/* 本机要发的 A 类数据长度 */
	j1939->from_other_ecu_proprietary.proprietary_A.total_bytes = MAX_PROPRIETARY_A;	/* 接收 A 类数据时预留的长度 */
	for (int i = 0; i < MAX_PROPRIETARY_B_PGNS; ++i)										/* B 类可能有多个 PGN，逐个初始化 */
	{
		j1939->this_proprietary.proprietary_B[i].total_bytes = MAX_PROPRIETARY_B;		/* 每个 B 类 PGN 的发送长度 */
		j1939->from_other_ecu_proprietary.proprietary_B[i].total_bytes = MAX_PROPRIETARY_B;	/* 每个 B 类 PGN 的接收长度 */
	}

	/* Clear other ECU addresses by setting the broadcast address to them */
	memset(j1939->other_ECU_address, 0xFF, 0xFF);			/* 255 个地址槽全部填 0xFF（表示空），注意第三个参数是字节数 0xFF=255 */
	j1939->number_of_cannot_claim_address = 0;				/* 地址声明失败计数清零 */
	j1939->number_of_other_ECU = 0;							/* 已发现的其他 ECU 个数清零 */

	/* This broadcast out this ECU NAME + address to all other ECU:s */
	SAE_J1939_Response_Request_Address_Claimed(j1939);		/* 向 0xFF 全局广播自己的 NAME，等于在说“我叫这个名字，我用这个地址，有冲突请让路” */

	/* This asking all ECU about their NAME + address */
	SAE_J1939_Send_Request_Address_Claimed(j1939, 0xFF);	/* 再反向请求全网把自己的 NAME 报一遍，用来建立 other_ECU_address 地址表 */

	/* OK */
	return true;											/* 初始化成功 */
}