/*
 * Request.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【请求 REQUEST，PGN 0xEA00】J1939 里“发数据”的大部分场景不是对方主动推，而是你先问一句：
 * “把你的软件标识(0xFEDA)发给我”。对方收到后，要么直接应答数据，要么用 ACK 拒绝。
 *
 * 数据场 3 字节（DLC=3）：
 *   data[0] 被请求 PGN 的低字节
 *   data[1] 被请求 PGN 的中字节
 *   data[2] 被请求 PGN 的高字节      ← 小端序，和高字节在前的网络序相反，很容易记错
 *
 * 一个重要用途：请求 PGN 0x00EE00（地址声明）时，全网 ECU 都会把 NAME 报一遍，
 * 这就是“发现网络上有哪些 ECU”的标准做法。
 */

#include "Transport_Layer.h"												/* 传输层头文件 */

/* Layers */
#include "../../ISO_11783/ISO_11783-7_Application_Layer/Application_Layer.h"	/* ISO 11783-7 阀类应答函数 */
#include "../SAE_J1939-73_Diagnostics_Layer/Diagnostics_Layer.h"			/* DM1/DM2/DM3 等诊断应答函数 */
#include "../SAE_J1939-71_Application_Layer/Application_Layer.h"			/* 标识类数据应答函数 */
#include "../SAE_J1939-81_Network_Management_Layer/Network_Management_Layer.h"	/* 地址声明相关函数 */

/*
 * Read a PGN request from another ECU about PGN information at this ECU. All listed PGN should be here
 * PGN: 0x00EA00 (59904)
 */
void SAE_J1939_Read_Request(J1939* j1939, uint8_t SA, uint8_t data[])
{
    uint32_t PGN = ((uint32_t)data[2] << 16) | ((uint32_t)data[1] << 8) | data[0];	/* 把 3 字节小端拼成 24 位 PGN；先强转 uint32_t 再移位，防止 uint8_t 左移溢出 */

    // Determine response DA for the existing DM request cases:
    //   - Broadcast request (DA=0xFF) → respond broadcast (BAM)
    //   - Unicast request              → respond to the requester (SA)
    uint8_t request_da     = (uint8_t)((j1939->ID >> 8) & 0xFFU);					/* 从当前帧 ID 里取出 PS 字段，即这条请求本来是发给谁的（0xFF=广播） */
    uint8_t dm_response_da = (request_da == 0xFFU) ? 0xFFU : SA;					/* 广播来的请求就用 BAM 广播回去；点对点来的请求就回给请求者 SA */

    switch (PGN)																	/* 按被请求的 PGN 分派，一个 case 对应一种数据 */
    {
        case PGN_ADDRESS_CLAIMED: SAE_J1939_Response_Request_Address_Claimed(j1939); break;	/* 别人问“你是谁”→ 广播自己的 NAME+地址(0xEE00) */
        case PGN_ACKNOWLEDGEMENT:													/* 下面这几个 PGN 本库只是“承认支持”，并不返回真实数据 */
        case PGN_COMMANDED_ADDRESS:													/* 命令式地址(0xFED8) */
        case PGN_ADDRESS_DELETE:													/* 地址删除(非标准) */
        case PGN_REQUEST:															/* 请求本身(0xEA00)，别人问你“请求报文支持吗” */
        case PGN_TP_CM:																/* 传输协议连接管理 */
        case PGN_TP_DT:																/* 传输协议数据传送 */
            SAE_J1939_Send_Acknowledgement(											/* 回一帧“我支持这个 PGN” */
                j1939,																/* ECU 上下文 */
                SA,																	/* 回给请求者 */
                CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_SUPPORTED,							/* 控制字节 = 接受且支持 */
                GROUP_FUNCTION_VALUE_NORMAL,										/* 组功能值 = 正常，无特殊原因 */
                PGN);																/* 把这个 PGN 原样回填进去 */
            break;
        case PGN_DM1: SAE_J1939_Response_Request_DM1(j1939, dm_response_da); break;	/* DM1：答应当前活动故障码；注意 DM1 通常已是周期广播，这里是按需再发一次 */
        case PGN_DM2:																/* DM2：历史故障码 */
            SAE_J1939_Response_Request_DM2(j1939, dm_response_da);					/* 先把 DM2 数据发出去 */
            SAE_J1939_Send_Acknowledgement(											/* 再补一帧 ACK，标准对 DM2 的要求 */
                j1939,
                SA,
                CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_SUPPORTED,
                GROUP_FUNCTION_VALUE_NORMAL,
                PGN);
            break;
        case PGN_DM3: SAE_J1939_Response_Request_DM3(j1939, SA); break;				/* DM3：清历史故障码，只允许点对点，所以固定回给 SA */
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_0:									/* ISO 11783-7：16 个辅助阀的预计流量，PGN 0xFE10~0xFE1F */
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_1:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_2:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_3:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_4:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_5:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_6:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_7:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_8:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_9:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_10:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_11:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_12:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_13:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_14:
        case PGN_AUXILIARY_VALVE_ESTIMATED_FLOW_15:
            ISO_11783_Response_Request_Auxiliary_Valve_Estimated_Flow(j1939, PGN & 0xFUL);	/* PGN 的低 4 位就是阀号 0~15，直接取出来当参数 */
            break;
        case PGN_GENERAL_PURPOSE_VALVE_ESTIMATED_FLOW:
            ISO_11783_Response_Request_General_Purpose_Valve_Estimated_Flow(j1939, SA);	/* 通用阀只有 1 个，点对点回给请求者 */
            break;
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_0:								/* ISO 11783-7：16 个辅助阀的实测位置，PGN 0xFF20~0xFF2F */
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_1:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_2:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_3:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_4:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_5:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_6:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_7:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_8:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_9:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_10:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_11:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_12:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_13:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_14:
        case PGN_AUXILIARY_VALVE_MEASURED_POSITION_15:
            ISO_11783_Response_Request_Auxiliary_Valve_Measured_Position(j1939, PGN & 0xFUL);	/* 同样用 PGN 低 4 位取阀号 */
            break;
        case PGN_SOFTWARE_IDENTIFICATION:
            SAE_J1939_Response_Request_Software_Identification(j1939, SA);			/* 回复软件标识（超过 8 字节会自动走 TP 多帧） */
            break;
        case PGN_ECU_IDENTIFICATION:
            SAE_J1939_Response_Request_ECU_Identification(j1939, SA);				/* 回复 ECU 标识（4 个 '*' 分隔字段，长的走 TP） */
            break;
        case PGN_COMPONENT_IDENTIFICATION:
            SAE_J1939_Response_Request_Component_Identification(j1939, SA);			/* 回复部件标识 */
            break;
        case PGN_VEHICLE_IDENTIFICATION:
            SAE_J1939_Response_Request_Vehicle_Identification(j1939, dm_response_da);	/* 回复 VIN 车架号（17 字节，必走 TP） */
            break;
        case PGN_PROPRIETARY_A: SAE_J1939_Response_Request_Proprietary_A(j1939, SA); break;	/* 回复厂商自定义 A 数据 */
        default:																	/* 其它 PGN：先看看是不是厂商自定义 B 的范围 */
            if (((PGN >= PGN_PROPRIETARY_B_START) && (PGN <= PGN_PROPRIETARY_B_END))
                || ((PGN >= PGN_PROPRIETARY_B2_START) && (PGN <= PGN_PROPRIETARY_B2_END)))
            {
                bool is_supported = false;											/* 出参：本机是否真的配置了这个 B 类 PGN */
                SAE_J1939_Response_Request_Proprietary_B(j1939, SA, PGN, &is_supported);	/* 试着应答；没配置的话函数里不会发数据 */
                if (is_supported)
                {
                    break;															/* 已经回过数据了，不再发 ACK */
                }
            }
            SAE_J1939_Send_Acknowledgement(											/* 走到这里说明“这个 PGN 我没有”，按标准回一帧“不支持” */
                j1939,
                SA,
                CONTROL_BYTE_ACKNOWLEDGEMENT_PGN_NOT_SUPPORTED,						/* 控制字节 = 拒绝，原因 PGN 不支持 */
                GROUP_FUNCTION_VALUE_NO_CAUSE,										/* 没有更具体的原因 */
                PGN);
            break;
    }
}

/*
 * Request PGN information at other ECU
 * PGN: 0x00EA00 (59904)
 */
ENUM_J1939_STATUS_CODES SAE_J1939_Send_Request(J1939 *j1939, uint8_t DA, uint32_t PGN_code) {
	uint8_t PGN[3];																/* 请求报文只有 3 字节数据 */
    PGN[0] = (uint8_t)(PGN_code);                 /* PGN least significant bit */	/* 低字节放第一个 */
    PGN[1] = (uint8_t)(PGN_code >> 8);            /* PGN mid bit */				/* 中字节 */
    PGN[2] = (uint8_t)(PGN_code >> 16);           /* PGN most significant bit */	/* 高字节放最后，小端序 */

    uint32_t ID = (0x18EAUL << 16) | ((uint32_t)(DA) << 8)						/* 0x18=优先级 6，0xEA=PF(PGN 0xEA00)；DA 放 PS 位置 */
                  | (uint32_t)(j1939->information_this_ECU.this_ECU_address);	/* 最后是本机源地址；每一步都强转 uint32_t 防止移位溢出 */
    return CAN_Send_Request(ID, PGN);											/* 硬件层的“发送请求”专用接口（有些驱动会顺便把 DLC 固定成 3） */
}