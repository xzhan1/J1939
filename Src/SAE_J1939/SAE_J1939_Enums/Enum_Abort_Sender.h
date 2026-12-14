/*
 * Enum_Abort_Sender.h
 *
 *  Created by ale-polimi on 13/10/26.
 *
 * 【谁发起的中止】用来在本地记录"这条 ABORT 是我发的还是对方发的"，
 * 排查问题时能一眼看出该怪发送端还是接收端。
 */

#ifndef SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_SENDER_H
#define SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_SENDER_H

/* Abort reason sender enums */
typedef enum {
    ORIGINATOR = 0x01U,		/* 1：发送方（原本要发数据的那一端）主动中止 */
    RESPONDER = 0x02U		/* 2：接收方（应答/收数据的那一端）主动中止 */
}ENUM_ABORT_SENDER_CODES;

#endif //SAE_J1939_SAE_J1939_ENUMS_SAE_J1939_ENUM_ABORT_SENDER_H