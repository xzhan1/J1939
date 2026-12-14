/*
 * component_identification.c
 *
 * 【测试用例 2：部件识别（PGN 0x00FEDA 家族）走 TP 多帧的回归测试】
 * 验证点：即使每个字段长度（10 字节）远小于 MAX_IDENTIFICATION，4 个字段 × 10 字节 = 40 字节，
 * 超过 8 字节单帧上限，必须走 RTS/CTS/DT/EOM 传输协议，并且接收端能原样拼回来。
 *
 * 与 transport_eom.c 的区别：这里不手工数"发几轮"，而是用 for 循环跑到队列清空为止（最多 32 轮），
 * 更接近真实项目里"主循环一直转"的使用方式。
 */

#include <stdio.h>
#include <string.h>
#include "Open_SAE_J1939/Open_SAE_J1939.h"

/* A synchronous, in-memory link. No CAN interface or device is opened. */
typedef struct {
    uint32_t id;
    uint8_t data[8];
} Frame;

static Frame frames[64];					/* 40 字节要 6 个 DT 包 + RTS/CTS/EOM，64 帧足够 */
static unsigned int sent;
static unsigned int received;

static void send_frame(uint32_t id, uint8_t dlc, uint8_t data[]) {	/* 发送回调：写入内存队列 */
    frames[sent].id = id;
    memset(frames[sent].data, 0, 8);
    memcpy(frames[sent].data, data, dlc);
    sent++;
}

static void read_frame(uint32_t *id, uint8_t data[], bool *is_new) {	/* 接收回调：从内存队列取 */
    *is_new = received < sent;
    if (*is_new) {
        *id = frames[received].id;
        memcpy(data, frames[received].data, 8);
        received++;
    }
}

static void delay_ms(uint8_t milliseconds) {
    (void)milliseconds;						/* 测试不需要真延时 */
}

/* A component identification that fits MAX_IDENTIFICATION still reassembles over TP after the length bounds. */
int main(void) {
    J1939 requester = {0};					/* 请求方 */
    J1939 responder = {0};					/* 应答方 */
    struct Component_identification *mine = &responder.information_this_ECU.this_identifications.component_identification;	/* 我要发出去的内容 */
    struct Component_identification *theirs = &requester.from_other_ecu_identifications.component_identification;			/* 我从总线上收回来解析出的内容 */
    const uint8_t length = 10;				/* 每个字段 10 字节（4 字段 × 10 = 40 字节，必然多帧） */
    unsigned int i;

    requester.information_this_ECU.this_ECU_address = 0x90;		/* 请求方地址 */
    responder.information_this_ECU.this_ECU_address = 0xA2;		/* 应答方地址 */
    mine->length_of_each_field = length;							/* 告诉协议栈"每个字段都是 10 字节" —— 这是解析的关键 */
    memcpy(mine->component_product_date, "2026-11-10", length);	/* 生产日期 10 字节 */
    memcpy(mine->component_model_name, "MODEL-0001", length);		/* 型号 10 字节 */
    memcpy(mine->component_serial_number, "SN12345678", length);	/* 序列号 10 字节 */
    memcpy(mine->component_unit_name, "UNIT-NAME!", length);		/* 单元名 10 字节 */
    CAN_Set_Callback_Functions(send_frame, read_frame, NULL, delay_ms);	/* 挂上内存收发 */

    SAE_J1939_Send_Request_Component_Identification(&requester, 0xA2);	/* 发请求 */
    for (i = 0; i < 32 && received < sent; i++) {					/* 最多跑 32 轮，或者队列读空了就停 */
        Open_SAE_J1939_Listen_For_Messages(&responder);				/* 应答方处理一轮 */
        Open_SAE_J1939_Listen_For_Messages(&requester);				/* 请求方处理一轮 */
    }																/* 两方轮流跑，等价于"两台 ECU 同时在线" */

    if (theirs->length_of_each_field != length ||					/* 校验字段长度 */
        memcmp(theirs->component_product_date, "2026-11-10", length) != 0 ||	/* 校验生产日期 */
        memcmp(theirs->component_model_name, "MODEL-0001", length) != 0 ||		/* 校验型号 */
        memcmp(theirs->component_serial_number, "SN12345678", length) != 0 ||	/* 校验序列号 */
        memcmp(theirs->component_unit_name, "UNIT-NAME!", length) != 0) {		/* 校验单元名 */
        fprintf(stderr, "Component identification was not reassembled\n");
        return 1;
    }
    return 0;														/* 全部一致，测试通过 */
}