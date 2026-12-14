/*
 * Listen_For_Messages.c
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【整个协议栈的心脏】一个“取帧 → 判断是谁发的、发给谁、是哪个 PGN → 丢给对应解析函数”的分发器。
 * 主循环里不停调用它，或者在 CAN 接收中断里调用它。
 *
 * 【29 位扩展 CAN ID 的拆法】（读懂下面几个 id0/id1/DA/SA 的关键）
 *   bit28~26 : 优先级 priority（0 最高，6 默认，7 最低）
 *   bit25    : 扩展数据页 EDP（一般 0）
 *   bit24    : 数据页 DP（一般 0）
 *   bit23~16 : PF  PDU Format，决定报文是“点对点”还是“广播”
 *   bit15~8  : PS  PDU Specific：PF<240 时它是目标地址 DA；PF>=240 时它是组扩展 GE
 *   bit7~0   : SA  Source Address 源地址
 * 所以：PGN = EDP+DP+PF(+PS)，只在 PF>=240 时才把 PS 算进 PGN。
 */

#include "Open_SAE_J1939.h"									/* 协议栈总头文件 */

/* Layers */
#include "../ISO_11783/ISO_11783-7_Application_Layer/Application_Layer.h"	/* ISO 11783-7 阀类报文的解析函数声明 */
#include "../Hardware/Hardware.h"							/* CAN_Read_Message / CAN_Get_Last_DLC 等硬件接口 */

/* This function should be called all the time, or be placed inside an interrupt listener */
ENUM_J1939_RX_MSG Open_SAE_J1939_Listen_For_Messages(J1939* j1939) {
	uint32_t ID = 0;										/* 存放读到的 29 位扩展 ID */
	uint8_t data[8] = {0};									/* 存放读到的 8 字节数据场，先清零防止硬件只填部分字节 */
	ENUM_J1939_RX_MSG rx_msg = RX_MSG_NONE;					/* 默认“这轮没有报文”，函数最后返回它 */
	bool is_new_message = CAN_Read_Message(&ID, data);		/* 问硬件要一帧；有报文返回 true，并把 ID/数据填进参数 */
	if(is_new_message) {									/* 只有真的收到了才往下解析 */
		/* Save latest */
		j1939->ID = ID;										/* 把原始 ID 存进上下文，方便上层调试/抓包对比 */
		memcpy(j1939->data, data, 8);						/* 把 8 字节数据整块拷进上下文 */
		j1939->ID_and_data_is_updated = true;				/* 置“有新消息”标志，上层（如 C++ 界面）据此刷新 */

		uint8_t id0 = ID >> 24;								/* 最高一字节：优先级(3 位)+EDP+DP，常见值 0x18(优先级 6)、0x1C(优先级 7)、0x0C、0x14 */
		uint8_t id1 = ID >> 16; /* PDU Format (PF) */		/* 右移 16 位后取低 8 位就是 PF：决定报文类型和 PGN 的算法 */
		uint8_t DA = ID >> 8; 	/* PDU Specific (PS) or destination address which is this ECU. if DA = 0xFF = broadcast to all ECU. Sometimes DA can be an ID number too */	/* PS：PF<240 时是目标地址；PF>=240 时是组扩展(属于 PGN 的一部分) */
		uint8_t SA = ID; 	/* Source address of the ECU that we got the message from */	/* 低 8 位：源地址，即“谁发的”，回复时要发给它 */

		uint32_t PGN;										/* 待计算的参数组编号 */

		/* Properly calculate PGN based on PF (id1) */
		if (id1 >= 240){									/* PF>=240 是“广播型 PDU2”，PS 属于 PGN 的一部分 */
    			PGN = (ID >> 8) & 0x3FFFFUL; /* Mask for including EDP, DP, PF, and PS in the PGN */	/* 保留 EDP+DP+PF+PS 共 18 位，把 PS 也算进 PGN */
		}else{												/* PF<240 是“点对点 PDU1”，PS 是目标地址，不属于 PGN */
    			PGN = (ID >> 8) & 0x3FF00UL; /* Mask for including EDP, DP, and PF only (exclude PS) */	/* 只保留 EDP+DP+PF，PS 位置补 0，所以点对点 PGN 形如 0xEA00 */
		}

		rx_msg = RX_MSG_NOT_SUPPORTED;						/* 先假定“是合法 J1939 但本库没实现”，下面命中哪个分支就改掉 */

		/* Read request from other ECU */
		if (id0 == 0x18 && id1 == 0xEA && (DA == j1939->information_this_ECU.this_ECU_address || DA == 0xFF)){	/* PF=0xEA 即 PGN 0xEA00 请求；发给本机或是广播才处理 */
			SAE_J1939_Read_Request(j1939, SA, data);		/* 解析“你要哪组数据”，并由本机自动组织应答（可能走 TP 多帧） */
			rx_msg = RX_MSG_REQ;							/* 告诉上层：这是一条请求 */
		}else if (id0 == 0x18 && id1 == 0xD9 && DA == j1939->information_this_ECU.this_ECU_address){	/* PF=0xD9 即 DM14 内存读写请求，只接受点对点 */
			SAE_J1939_Read_Request_DM14(j1939, SA, data);	/* 解析 DM14，判断能不能给对方读内存，并准备 DM15 应答 */
			rx_msg = RX_MSG_REQ_DM14;

		/* Read status from other ECU */
		}else if(id0 == 0x18 && id1 == 0xE8 && DA == j1939->information_this_ECU.this_ECU_address){	/* PF=0xE8 即 ACK 应答，点对点 */
			SAE_J1939_Read_Acknowledgement(j1939, SA, data);	/* 解析对方是接受、拒绝还是忙 */
			rx_msg = RX_MSG_ACK;
		}else if (id0 == 0x18 && id1 == 0xD8 && DA == j1939->information_this_ECU.this_ECU_address){	/* PF=0xD8 即 DM15 内存请求应答 */
			SAE_J1939_Read_Response_DM15(j1939, SA, data);	/* 解析允许的字节数、状态、密钥种子 */
			rx_msg = RX_MSG_DM15;
		}else if(id0 == 0x18 && id1 == 0xD7 && DA == j1939->information_this_ECU.this_ECU_address){	/* PF=0xD7 即 DM16 二进制数据块 */
			SAE_J1939_Read_Binary_Data_Transfer_DM16(j1939, SA, data);	/* 把数据块存进 dm16.raw_binary_data */
			rx_msg = RX_MSG_DM16;

		/* Read Transport Protocol information from other ECU */
		}else if((id0 == 0x1C || id0 == 0x18) && id1 == 0xEC && (DA == j1939->information_this_ECU.this_ECU_address || DA == 0xFF)){	/* PF=0xEC 即 TP.CM；0x1C=优先级 7（BAM 广播常用），0x18=优先级 6（点对点常用） */
			SAE_J1939_Read_Transport_Protocol_Connection_Management(j1939, SA, data);	/* 解析 RTS/CTS/EOM/ABORT 等控制字节，推进多帧传输状态机 */
			rx_msg = RX_MSG_TP_CONN_MANAGEMENT;
		}else if ((id0 == 0x1C || id0 == 0x18) && id1 == 0xEB && (DA == j1939->information_this_ECU.this_ECU_address || DA == 0xFF)){	/* PF=0xEB 即 TP.DT 数据包 */
			SAE_J1939_Read_Transport_Protocol_Data_Transfer(j1939, SA, data, CAN_Get_Last_DLC());	/* DLC 是“这帧实际几个字节”，末包可能不足 7 字节有效数据 */
			rx_msg = RX_MSG_TP_CONN_DATA_TRANSFER;

		/* Read response request from other ECU - This are response request. They are responses from other ECU about request from this ECU */
		}else if (id0 == 0x14 && id1 == 0xEF && DA == 0x23) {	/* 优先级 5、PF=0xEF 的厂商自定义 A；这里 DA 写死 0x23，是作者例程里固定的一对地址 */
			SAE_J1939_Read_Response_Request_Proprietary_A(j1939, SA, data);										/* Manufacturer specific data */
			rx_msg = RX_MSG_RESP_REQ_PROPRIETARY_A;
		}else if (((PGN >= PGN_PROPRIETARY_B_START) && (PGN <= PGN_PROPRIETARY_B_END)) || 					/* PGN 落在厂商自定义 B 的第一个区间 0xFF00~0xFF7F */
				  ((PGN >= PGN_PROPRIETARY_B2_START) && (PGN <= PGN_PROPRIETARY_B2_END))) {					/* 或第二个区间 0xFF80~0xFFFF */
			SAE_J1939_Read_Response_Request_Proprietary_B(j1939, SA, PGN, data);								/* Manufacturer specific data (B) */	/* 要把 PGN 也传进去，因为不同 PGN 对应不同缓冲区 */
			rx_msg = RX_MSG_RESP_REQ_PROPRIETARY_B;
		}else if (id0 == 0x18 && id1 == 0xEE && DA == 0xFF && SA != 0xFE){	/* PF=0xEE 是 NAME 广播(地址声明)；254=空地址表示“声明失败”，这里先排除 */
			SAE_J1939_Read_Response_Request_Address_Claimed(j1939, SA, data);									/* This is a broadcast response request */	/* 记录对方 NAME，处理地址冲突（谁的 NAME 小谁赢） */
			rx_msg = RX_MSG_RESP_REQ_ADDR_CLAIMED;
		}else if (id0 == 0x18 && id1 == 0xEE && DA == 0xFF && SA == 0xFE) {	/* 源地址 254 = 空地址，说明有 ECU 声明失败，网络里地址冲突严重 */
			SAE_J1939_Read_Address_Not_Claimed(j1939, SA, data);												/* This is error */
			rx_msg = RX_MSG_ADDR_NOT_CLAIMED;

		}else if (id0 == 0x18 && id1 == 0xFE && DA == 0xCA){	/* PF=0xFE，PS=0xCA → PGN 0xFECA，DM1 当前活动故障码 */
			SAE_J1939_Read_Response_Request_DM1(j1939, SA, data, 1); 											/* Assume that errors_dm1_active = 1 */	/* 最后一个参数表示“这一帧里先按 1 个故障算”，多故障分帧时会再累加 */
			rx_msg = RX_MSG_RESP_REQ_DM1;
		}else if (id0 == 0x18 && id1 == 0xFE && DA == 0xCB){	/* PS=0xCB → PGN 0xFECB，DM2 历史故障码 */
			SAE_J1939_Read_Response_Request_DM2(j1939, SA, data, 1); 											/* Assume that errors_dm2_active = 1 */
			rx_msg = RX_MSG_RESP_REQ_DM2;
		}else if (id0 == 0x18 && id1 == 0xFE && DA == 0xDA){	/* PS=0xDA → PGN 0xFEDA，软件标识 */
			SAE_J1939_Read_Response_Request_Software_Identification(j1939, SA, data);							/* 把 ASCII 标识存进 from_other_ecu_identifications */
			rx_msg = RX_MSG_RESP_REQ_SOFTWARE_IDENTIFICATION;
		}else if (id0 == 0x18 && id1 == 0xFD && DA == 0xC5){	/* PF=0xFD，PS=0xC5 → PGN 0xFDC5，ECU 标识 */
			SAE_J1939_Read_Response_Request_ECU_Identification(j1939, SA, data);								/* 按 '*' 拆 4 个字段 */
			rx_msg = RX_MSG_RESP_REQ_ECU_IDENTIFICATION;
		}else if (id0 == 0x18 && id1 == 0xFE && DA == 0xEB){	/* PS=0xEB → PGN 0xFEEB，部件标识 */
			SAE_J1939_Read_Response_Request_Component_Identification(j1939, SA, data);
			rx_msg = RX_MSG_RESP_REQ_COMPONENT_IDENTIFICATION;
		}else if (id0 == 0x0C && id1 == 0xFE && DA >= 0x10 && DA <= 0x1F){	/* ISO 11783-7：PGN 0xFE10~0xFE1F，辅助阀预计流量，PS 的低 4 位就是阀号 */
			ISO_11783_Read_Response_Request_Auxiliary_Estimated_Flow(j1939, SA, DA & 0xF, data);				/* DA & 0xF = Valve number. Total 16 valves from 0 to 15 */
			rx_msg = RX_MSG_RESP_REQ_AUX_ESTIMATED_FLOW;
		}else if (id0 == 0x0C && id1 == 0xC6 && DA == j1939->information_this_ECU.this_ECU_address){	/* PGN 0xC600，通用阀预计流量，点对点 */
			ISO_11783_Read_Response_Request_General_Purpose_Valve_Estimated_Flow(j1939, SA, data);
			rx_msg = RX_MSG_RESP_REQ_GP_VALVE_ESTIMATED_FLOW;
		}else if (id0 == 0x0C && id1 == 0xFF && DA >= 0x20 && DA <= 0x2F) {	/* PGN 0xFF20~0xFF2F，辅助阀实测位置 */
			ISO_11783_Read_Response_Request_Auxiliary_Valve_Measured_Position(j1939, SA, DA & 0xF, data); 		/* DA & 0xF = Valve number. Total 16 valves from 0 to 15 */
			rx_msg = RX_MSG_RESP_REQ_AUX_VALVE_MEASURED_POSITION;

		/* Read command from other ECU */
		}else if (id0 == 0x0C && id1 == 0xFE && DA >= 0x30 && DA <= 0x3F){	/* PGN 0xFE30~0xFE3F，辅助阀指令（别人命令本机开阀） */
			ISO_11783_Read_Auxiliary_Valve_Command(j1939, SA, DA & 0xF, data); 									/* DA & 0xF = Valve number. Total 16 valves from 0 to 15 */
			rx_msg = RX_MSG_AUX_VALVE_CMD;
		}else if (id0 == 0x0C && id1 == 0xC4 && DA == j1939->information_this_ECU.this_ECU_address){	/* PGN 0xC400，通用阀指令 */
			ISO_11783_Read_General_Purpose_Valve_Command(j1939, SA, data);										/* General Purpose Valve Command have only one valve */
			rx_msg = RX_MSG_GP_VALVE_CMD;
		}else if (id0 == 0x0 && id1 == 0x2 && (DA == j1939->information_this_ECU.this_ECU_address || DA == 0xFF)) {	/* 不是 J1939：PF=0x02 属于专用协议区（地址删除是部分厂家的扩展用法） */
			SAE_J1939_Read_Address_Delete(j1939, data);															/* Not a SAE J1939 standard */
			rx_msg = RX_MSG_NOT_SAE_J1939;

		} else {
			rx_msg = RX_MSG_UNKNOWN;																			/* The message was not meant for this ECU */	/* 都不匹配：可能是发给别人的报文，或本库还没实现的 PGN */
		}
		/* Add more else if statement here */				/* 要支持新的 PGN，就在这里加一条 else if，再写对应的 Read_ 函数 */
	}
	return rx_msg;											/* 返回分类结果，调用者据此做后续处理（UI 刷新、业务逻辑等） */
}