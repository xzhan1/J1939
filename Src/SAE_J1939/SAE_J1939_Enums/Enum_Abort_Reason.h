/*
 * Enum_Abort_Reason.h
 *
 *  Created by ale-polimi on 13/10/26.
 *
 * 【ABORT 原因码】当 TP 会话被中止（TP.CM 控制字节 0xFF），data[1] 要填"为什么中止"。
 * 抓到一条 ABORT 报文时，读 data[1] 对照本表，就能立刻知道是谁、因为什么原因放弃传输。
 * 注意：data[2] 是"造成中止的那个数据包的序号"，0xFF 表示不针对具体包。
 */

#ifndef SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_REASON_H
#define SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_REASON_H

/* Abort reason bytes enums */
typedef enum {
    ALREADY_IN_CONN_MGMT_SESSION = 0x01U,		/* 1：已经有一个连接管理会话在跑，不能同时开第二个 */
    NOT_ENOUGH_RESOURCES = 0x02U,				/* 2：资源不足（缓冲区/内存不够） */
    TIMEOUT = 0x03U,							/* 3：超时（等 CTS 或等 DT 太久） */
    CTS_RCVD_DURING_DATA_TRANSFER = 0x04U,		/* 4：数据传送过程中又收到 CTS，时序非法 */
    MAX_RETRANSMIT_REACHED = 0x05U,				/* 5：重传次数达上限 */
    UNEXPECTED_DT_PACKET = 0x06U,				/* 6：收到不认识的 DT 包（比如没开会话就来 DT） */
    BAD_SN = 0x07U,								/* 7：包序号非法（SN 超范围/乱序） */
    DUPLICATE_SN = 0x08U,						/* 8：包序号重复 */
    TOTAL_MSG_SIZE_TOO_BIG = 0x09U,				/* 9：总长度超过协议允许上限（本库一般是 1785 字节） */
    GENERIC = 0xFAU								/* 250：通用/未分类错误 */
}ENUM_ABORT_BYTES_CODES;

#endif //SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_REASON_H