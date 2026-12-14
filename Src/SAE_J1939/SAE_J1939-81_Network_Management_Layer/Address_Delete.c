/*
 * Address_Delete.c
 *
 *  Created on: 20 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【地址删除，PGN 0x000002】注意：这不是 SAE J1939 标准报文，是本库自定义的“清理地址表”快捷方式。
 * 用途：某台 ECU 换地址/下线后，通知大家把旧地址从地址表里划掉，避免后续还往死地址发报文。
 * 数据只有 1 字节有效：data[0] = 要删除的旧地址，其余填 0xFF。
 */

#include "Network_Management_Layer.h"								/* 网络管理层头文件 */

/* 各层头文件 */
#include "../../Hardware/Hardware.h"								/* 硬件发送 */

/* * 这不是 SAE J1939 标准报文，只用于删除 j1939->ECU_address 里的地址 * PGN: 0x000002 (2) */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Address_Delete(J1939 *j1939, uint8_t DA, uint8_t old_ECU_address) {
	/* 在本机删掉某个其他 ECU 的地址 */
	uint8_t i;
	for(i = 0; i < j1939->number_of_other_ECU; i++){				/* 先擦自己的地址表 */
		if(old_ECU_address == j1939->other_ECU_address[i]){			/* 找到这个旧地址 */
			j1939->other_ECU_address[i] = 0xFF;						/* 标记为空槽 */
			j1939->number_of_other_ECU--;							/* 在线 ECU 计数 -1 */
		}
	}

	/* 向其他 ECU 发送删除命令——通告 old_ECU_address 这个地址已不再使用 */
	uint32_t ID = (0x0002 << 16) | (DA << 8) | j1939->information_this_ECU.this_ECU_address;	/* 优先级 0（最高）+ PF=0x02 的私有扩展用法；DA 放 PS */
	uint8_t data[8];
	data[0] = old_ECU_address;										/* 第 1 字节：要删的地址 */
	data[1] = data[2] = data[3] = data[4] = data[5] = data[6] = data[7] = 0xFF;  /* 保留位 */	/* 其余保留字节链式赋值，全填 0xFF */
	return CAN_Send_Message(ID, data);								/* 广播出去 */
}

/* * 这不是 SAE J1939 标准报文，只用于删除 j1939->ECU_address 里的地址 * PGN: 0x000002 (2) */
void SAE_J1939_Read_Address_Delete(J1939 *j1939, uint8_t data[]) {
	/* 在本机删掉某个其他 ECU 的地址 */
	uint8_t i, old_ECU_address = data[0];							/* 取出要删的地址 */
	for(i = 0; i < j1939->number_of_other_ECU; i++){				/* 在自己的地址表里查找 */
		if(old_ECU_address == j1939->other_ECU_address[i]){			/* 找到就清空 */
			j1939->other_ECU_address[i] = 0xFF;
			j1939->number_of_other_ECU--;							/* 计数同步减少 */
		}
	}
}