/*
 * Enum_NAME.h
 *
 *  Created on: 15 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【NAME（64 位设备名）相关取值表】
 * 每个 J1939 节点都有一份 64 位 NAME，上电后用它申请地址（地址声明报文 PGN 0x00EE00）。
 * NAME 的字段顺序（从高位到低位）：
 *   bit 63..60 任意地址能力 | 59..56 行业组 | 55..49 车辆系统实例 | 48..40 车辆系统 | 39..35 功能
 *   | 34..32 功能实例 | 31..21 制造商代码 | 20..0 身份号
 * 本文件提供行业组、功能、制造商代码、任意地址能力的常用取值。
 */

#ifndef SAE_J1939_ENUMS_SAE_J1939_ENUM_NAME_H_
#define SAE_J1939_ENUMS_SAE_J1939_ENUM_NAME_H_

/* NAME fields enums */
typedef enum {
	/* Manufacturer code */
	MANUFACTURER_CODE_SONCEBOZ = 0x147U,						/* 制造商代码：Sonceboz（示例） */
	MANUFACTURER_CODE_GRAYHILL = 0x126U,						/* 制造商代码：Grayhill（示例） */
	/* Industry group */
	INDUSTRY_GROUP_GLOBAL = 0x0U,								/* 0：全球通用（不限定行业） */
	INDUSTRY_GROUP_ON_HIGHWAY = 0x1U,							/* 1：公路车辆（卡车/客车） */
	INDUSTRY_GROUP_AGRICULTURAL_AND_FORESTRY = 0x2U,			/* 2：农林机械（ISOBUS 常在这组） */
	INDUSTRY_GROUP_CONSTRUCTION = 0x3U,							/* 3：工程机械（挖机/装载机） */
	INDUSTRY_GROUP_MARINE = 0x4U,								/* 4：船舶 */
	INDUSTRY_GROUP_INDUSTRIAL_CONTROL_PROCESS = 0x5U,			/* 5：工业控制过程 */
	INDUSTRY_GROUP_RESERVED_6 = 0x6U,							/* 6：保留 */
	INDUSTRY_GROUP_RESERVED_7 = 0x7U,							/* 7：保留 */
	/* Function */
	FUNCTION_AUXILIARY_VALVES_CONTROL= 0x81U,					/* 功能：辅助阀控制（ISO 11783-7） */
	FUNCTION_VDC_MODULE = 0x87U,								/* 功能：车辆动态控制模块 */
	/* Select of of them if you want the ECU to take own decision to change its own ECU address */
	ARBITRARY_ADDRESS_CAPABLE_NOT_CAPABLE = 0x0U,				/* 0：地址固定，不能让出地址（"不 capable"） */
	ARBITRARY_ADDRESS_CAPABLE_CAPABLE = 0x1U					/* 1：当地址冲突时愿意自动换一个地址 */
	/* Add more here */											/* 需要更多取值就加在这里 */
}ENUM_NAME_CODES;

#endif /* SAE_J1939_ENUMS_SAE_J1939_ENUM_NAME_H_ */