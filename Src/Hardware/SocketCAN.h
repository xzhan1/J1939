/*
 * SocketCAN.h
 *
 * 【SocketCAN 模块的对外声明】只有 SOCKETCAN 平台会用到。
 * 两个可以编译期覆盖的宏（用 -D 传进来即可）：
 *   SOCKETCAN_IFNAME      网卡名，默认 "can0"
 *   SOCKETCAN_RCVTIMEOUT  读超时（毫秒），默认 1ms；填 0 表示不超时，read() 会一直阻塞
 */

#ifndef OPENSAE_SOCKETCAN_H						/* 头文件防重复包含 */
#define OPENSAE_SOCKETCAN_H

#ifdef __cplusplus
extern "C" {									/* 让 C++ 代码能按 C 的方式链接这些函数 */
#endif

#ifndef SOCKETCAN_IFNAME
#define SOCKETCAN_IFNAME "can0"					/* 默认 CAN 网卡名，RK3568 上常见 can0/can1 */
#endif

#ifndef SOCKETCAN_RCVTIMEOUT
/* Set the read timeout of the bus in milliseconds, 0 means no timeout and it will block on read operations */
#define SOCKETCAN_RCVTIMEOUT 1					/* 1ms 超时：主循环 poll 时不会被永久卡住 */
#endif

#include <stdint.h>								/* uint8_t / uint32_t */

int socketcan_receive(uint32_t *ID, uint8_t data[], bool *is_new_message);	/* 收一帧：回填 ID/数据/有无新报文 */
uint8_t socketcan_get_last_dlc(void);										/* 上一帧实际长度 */
int socketcan_transmit(uint32_t ID, uint8_t data[], uint8_t DLC);			/* 发一帧，成功返回 0 */
int socketcan_setup(const char *ifname);									/* 打开并绑定网卡，成功返回 0 */

#ifdef __cplusplus
}
#endif

#endif