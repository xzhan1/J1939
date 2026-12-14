/*
 * Enum_Valves.h
 * （原文件名注释写的是 Enum_Auxiliary_And_General_Purpose_Valves.h）
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【ISO 11783-7 液压阀的取值表】用于辅助阀（Auxiliary Valve）和通用阀（General Purpose Valve）报文。
 * 阀的控制/反馈字段里有 4 个"半字节（4 bit）"量，本文件就是它们的合法取值：
 *   阀状态（Valve State）  —— 命令报文里"要它升/降/浮/中位"
 *   退出码（Exit Code）    —— 反馈报文里"本次动作怎么结束的"，0xF 表示未使用
 *   失效安全（Fail Safe）  —— 反馈报文里"是否已进入失效保护"
 *   限位（Limit）          —— 反馈报文里"是否顶到行程两端"，0x7 表示未使用
 */

#ifndef ISO_11783_ISO_11783_ENUMS_ISO_11783_ENUM_AUXILIARY_AND_GENERAL_PURPOSE_VALVES_H_
#define ISO_11783_ISO_11783_ENUMS_ISO_11783_ENUM_AUXILIARY_AND_GENERAL_PURPOSE_VALVES_H_

/* Enums for valve commands */
typedef enum {
	VALVE_STATE_NEUTRAL = 0x00U,			/* 0：中位（不动作，油路封闭） */
	VALVE_STATE_EXTEND = 0x1U,				/* 1：伸出（油缸往外推） */
	VALVE_STATE_RETRACT = 0x2U,				/* 2：缩回 */
	VALVE_STATE_FLOATING = 0x3U,			/* 3：浮动（两腔通回油，可自由拖动） */
	VALVE_STATE_INITIALISATION = 0xAU,		/* 10：初始化中（上电自检/找零位） */
	VALVE_STATE_ERROR = 0xEU				/* 14：故障状态 */
}ENUM_VALVE_STATE_CODES;

typedef enum {
	EXIT_CODE_NOT_USED = 0x1FU				/* 31：退出码字段未使用（4 bit 全 1） */
}ENUM_EXIT_CODE_CODES;

typedef enum {
	FAIL_SAFE_MODE_BLOCKED = 0x0U,			/* 0：失效安全被禁止（阀仍可动作） */
	FAIL_SAFE_MODE_ACTIVATED = 0x1U			/* 1：失效安全已激活（阀被强制回到安全位） */
}ENUM_FAIL_SAFE_MODE_CODES;

typedef enum {
	LIMIT_NOT_USED = 0x7U					/* 7：限位字段未使用（3 bit 全 1） */
}ENUM_LIMIT_CODES;

#endif /* ISO_11783_ISO_11783_ENUMS_ISO_11783_ENUM_AUXILIARY_AND_GENERAL_PURPOSE_VALVES_H_ */