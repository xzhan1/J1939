/*
 * DM3.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【DM3 清除历史故障，PGN 0xFECC】本质是“清空 DM2 的历史记录”，不是真的擦除 ECU 里的故障存储器。
 * 流程：维修人员发一条 DM3 请求 → ECU 把 dm2 缓存清零 → 再按 DM2 格式把“空列表”回一份，
 * 对方看到 SPN=0 就知道历史已经清干净了。所以这个文件只有 2 个函数。
 */

#include "Diagnostics_Layer.h"										/* 诊断层头文件 */

/* Layers */
#include "../SAE_J1939-21_Transport_Layer/Transport_Layer.h"		/* 请求报文接口 */

/*
 * Request DM3 from another ECU
 * PGN: 0x00FECC (65228)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request_DM3(J1939 *j1939, uint8_t DA) {
	return SAE_J1939_Send_Request(j1939, DA, PGN_DM3);				/* 请求对方清除历史故障码 */
}

/*
 * Response the request of DM3 (clear DM2, which is previously active errors from DM1 codes) to other ECU about this ECU
 * PGN: 0x00FECC (65228)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Response_Request_DM3(J1939* j1939, uint8_t DA) {
	memset(&j1939->this_dm.dm2, 0, sizeof(j1939->this_dm.dm2)); 		/* This set all fields of dm2 to 0 */	/* 把本机历史故障缓存整块清零：SPN/FMI/次数/灯状态全部归零 */
	j1939->this_dm.errors_dm2_active = 0;							/* 历史故障条数也清零 */
																		/* Removed assigning FMI to 31.  Fixed DMx active message count to not rely on this value */	/* 作者原注释：不再用 FMI=31 表示“无故障”，改成靠条数判断 */
	return SAE_J1939_Response_Request_DM2(j1939, DA);					/* Send DM2 codes to the ECU who send the request */	/* 再按 DM2 格式回一帧“空列表”，向请求方确认已清除 */
}