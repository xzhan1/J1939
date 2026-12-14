/*
 * transport_eom.c
 *
 * 【测试用例 1：传输协议（TP）的 EOM_ACK 回归测试】
 * 它验证一个具体 bug 不再复现：多发帧会话的最后包到达后，应答方要回 EOM_ACK（19），
 * 并且其中"总字节数 16 / 总包数 3"不能被 ABORT 字段覆盖。
 *
 * 这个测试完全不碰真实 CAN 硬件 —— 用两个内存环形队列模拟总线，
 * 两台虚拟 ECU（requester / responder）交替"被踢"（Listen_For_Messages）来推进状态机。
 * 这是理解 TP 时序最好的样本，建议对照 Transport_Protocol_*.c 一起看。
 */

#include <stdio.h>
#include <string.h>
#include "Open_SAE_J1939/Open_SAE_J1939.h"

/* A synchronous, in-memory link. No CAN interface or device is opened. */
typedef struct {							/* 一帧的简化表示 */
    uint32_t id;							/* 29 位 ID */
    uint8_t data[8];						/* 8 字节数据 */
} Frame;

static Frame frames[16];					/* 最多缓存 16 帧 */
static unsigned int sent;					/* 已发出多少帧（写指针） */
static unsigned int received;				/* 已取走多少帧（读指针） */

static void send_frame(uint32_t id, uint8_t dlc, uint8_t data[]) {	/* 对应"发送 8 字节"回调 */
    frames[sent].id = id;								/* 存 ID */
    memset(frames[sent].data, 0, 8);					/* 先清零 */
    memcpy(frames[sent].data, data, dlc);				/* 只拷 dlc 字节 */
    sent++;												/* 写指针前进 */
}

static void read_frame(uint32_t *id, uint8_t data[], bool *is_new) {	/* 对应"取一帧"回调 */
    *is_new = received < sent;							/* 有积压没读完 → 有新报文 */
    if (*is_new) {
        *id = frames[received].id;						/* 取出 ID */
        memcpy(data, frames[received].data, 8);			/* 整 8 字节拷出 */
        received++;										/* 读指针前进 */
    }
}

static void delay_ms(uint8_t milliseconds) {
    (void)milliseconds;									/* 测试里不需要真的等，直接忽略（(void) 是为了消掉"未使用参数"警告） */
}

int main(void) {
    J1939 requester = {0};								/* 请求方虚拟 ECU，全部字段初始化为 0 */
    J1939 responder = {0};								/* 应答方虚拟 ECU */
    const uint8_t software[15] = "SAE J1939!!!";		/* 15 字节软件标识（不含结尾 0，长度正好 15） */
    const uint8_t expected_eom[8] = {0x13, 16, 0, 3, 0xFF, 0xDA, 0xFE, 0};	/* 期望的 EOM_ACK：控制字节 19(0x13)、总字节 16、总包 3、PGN FE DA 00 */
    unsigned int i;

    requester.information_this_ECU.this_ECU_address = 0x90;		/* 请求方地址 0x90 */
    responder.information_this_ECU.this_ECU_address = 0xA2;		/* 应答方地址 0xA2 */
    responder.information_this_ECU.this_identifications.software_identification.number_of_fields = 15;	/* 应答方准备了 15 字节 */
    memcpy(responder.information_this_ECU.this_identifications.software_identification.identifications, software, 15);	/* 填进标识缓冲区 */
    CAN_Set_Callback_Functions(send_frame, read_frame, NULL, delay_ms);	/* 把内存收发函数挂到硬件层（抓包回调传 NULL） */

    SAE_J1939_Send_Request_Software_Identification(&requester, 0xA2);	/* 第 1 步：请求方发 REQUEST（PGN 0xFEDA）给 0xA2 */
    Open_SAE_J1939_Listen_For_Messages(&responder); /* request -> RTS */	/* 第 2 步：应答方收到请求，回 RTS（16） */
    Open_SAE_J1939_Listen_For_Messages(&requester); /* RTS -> CTS */		/* 第 3 步：请求方收到 RTS，回 CTS（17）允许发包 */
    for (i = 0; i < 3; i++) {											/* 循环 3 轮，每轮搬一个 DT 包 */
        Open_SAE_J1939_Listen_For_Messages(&responder); /* CTS -> DT */	/* 应答方看到 CTS，发一个 DT 包（7 字节） */
        Open_SAE_J1939_Listen_For_Messages(&requester); /* DT -> CTS/EOM */	/* 请求方收到 DT；收到最后一包时回 EOM_ACK */
    }

    if (requester.from_other_ecu_identifications.software_identification.number_of_fields != 15 ||	/* 校验拼包长度 */
        memcmp(requester.from_other_ecu_identifications.software_identification.identifications, software, 15) != 0) {	/* 校验内容逐字节一致 */
        fprintf(stderr, "Software identification was not reassembled\n");	/* 拼包失败 */
        return 1;															/* 非 0 退出码 = 测试失败 */
    }

    /* The final DT must produce EOM, not overwrite its totals with abort fields. */
    if (sent != received + 1 || frames[received].id != 0x1CECA290UL ||	/* 还剩恰好 1 帧未读，且 ID = 0x1CECA290（PF=0xEC 是 TP.DT，DA=0xA2，SA=0x90） */
        memcmp(frames[received].data, expected_eom, 8) != 0) {			/* 且这帧内容正是 EOM_ACK */
        fprintf(stderr, "EOM must acknowledge 16 bytes in 3 packets\n");
        return 1;
    }

    Open_SAE_J1939_Listen_For_Messages(&responder);						/* 第 4 步：应答方收到 EOM_ACK，清理会话 */
    if (responder.from_other_ecu_tp_cm.total_number_of_bytes_received != 16 ||	/* 发送方应记录"共发 16 字节" */
        responder.from_other_ecu_tp_cm.total_number_of_packages_received != 3) {	/* "共发 3 包" */
        fprintf(stderr, "Sender received incorrect completion totals\n");
        return 1;
    }
    return 0;															/* 全部通过 */
}