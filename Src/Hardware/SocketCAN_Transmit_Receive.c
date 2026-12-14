/*
 * SocketCAN_Transmit_Receive.c
 *
 *  Created on: 24 june 2025
 *      Author: Rickard Hallerbäck
 *
 * 【Linux SocketCAN 实现】如果你在 RK3568 / 树莓派 / Ubuntu 这类 Linux 上跑 J1939，
 * 这个文件就是硬件层。Linux 把 CAN 设备抽象成网络设备（can0、can1…），
 * 用标准 socket 接口读写，不需要任何第三方库。
 *
 * 使用前提（在终端里先配好）：
 *   sudo ip link set can0 type can bitrate 250000     # J1939 常用 250k 或 500k
 *   sudo ip link set up can0
 * 之后程序里 socketcan_setup("can0") 即可收发。
 *
 * 编译：-DOPENSAE_J1939_TARGET_PLATFORM=SOCKETCAN
 */

#include <errno.h>						/* errno 错误码 */
#include <stdbool.h>					/* bool */
#include <stdio.h>						/* printf / perror */
#include <stdlib.h>						/* exit 等 */
#include <string.h>						/* strcpy / memset / memcpy */
#include <unistd.h>						/* read / write / close / usleep */

#include <sys/ioctl.h>					/* ioctl：查询网卡索引 */
#include <sys/socket.h>					/* socket / bind / setsockopt */
#include <sys/types.h>					/* 基础类型 */

#include <linux/can.h>					/* struct can_frame：Linux CAN 帧结构 */
#include <linux/can/raw.h>				/* CAN_RAW 原始套接字 */
#include <net/if.h>						/* struct ifreq / if_nametoindex，网卡名字 */

#include "SocketCAN.h"					/* 本模块自己的声明（默认网卡名、超时时间等） */

// Global variables
int can_socket = -1;					/* CAN 套接字描述符，-1 表示未打开 */
bool can_initialized = false;			/* 是否已初始化完成 */
static uint8_t can_last_dlc = 8;		/* 上一帧的实际长度，供 CAN_Get_Last_DLC() 读取 */

// Function to initialize SocketCAN
int socketcan_setup(const char *ifname) {	/* 参数：网卡名，例如 "can0" */
  struct ifreq ifr;						/* 用来查询网卡索引的结构体 */
  struct sockaddr_can addr;				/* CAN 套接字地址 */
  struct timeval tv = {.tv_sec = SOCKETCAN_RCVTIMEOUT / 1000,					/* 读超时：毫秒换算成秒 */
                       .tv_usec = (SOCKETCAN_RCVTIMEOUT % 1000) * 1000};		/* 余下的毫秒换算成微秒 */

  if (can_initialized) {
    return 0; // Already initialized	/* 已经初始化过就直接返回，重复调用是安全的 */
  }

  // Create the socket
  can_socket = socket(PF_CAN, SOCK_RAW, CAN_RAW);	/* 创建 CAN 原始套接字：协议族 PF_CAN，类型 RAW */
  if (can_socket < 0) {								/* 创建失败（没装 can 驱动/没权限） */
    perror("Error while opening CAN socket");
    return -1;
  }

  if (SOCKETCAN_RCVTIMEOUT > 0) {
    // Setting a SOCKETCAN_RCVTIMEOUT-second read timeout
    if (setsockopt(can_socket, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {	/* 设置读超时，避免 read() 永久阻塞 */
      perror("setsockopt(SO_RCVTIMEO)");
      close(can_socket);							/* 出错要把已打开的 socket 关掉，防止句柄泄漏 */
      return -1;
    }
  }

  // Disable reception of own messages
  int disable_loopback = 0;							/* 0 = 不回环：自己发的报文不会又收到一遍 */
  if (setsockopt(can_socket, SOL_CAN_RAW, CAN_RAW_RECV_OWN_MSGS,
                 &disable_loopback, sizeof(disable_loopback)) < 0) {
    perror("Error disabling loopback");
    close(can_socket);
    return -1;
  }

  // Specify the CAN interface
  strcpy(ifr.ifr_name, ifname);						/* 把网卡名拷进 ifreq */
  if (ioctl(can_socket, SIOCGIFINDEX, &ifr) < 0) {	/* 用 ioctl 换取网卡索引号 */
    fprintf(stderr, "Error getting interface index for '%s'", ifname);
    close(can_socket);
    can_socket = -1;								/* 复位成未初始化状态 */
    return -1;
  }

  // Bind the socket to the CAN interface
  addr.can_family = AF_CAN;							/* 地址族固定 AF_CAN */
  addr.can_ifindex = ifr.ifr_ifindex;				/* 绑定到刚才查到的网卡 */
  if (bind(can_socket, (struct sockaddr *)&addr, sizeof(addr)) < 0) {	/* 绑定失败（网卡没 up？） */
    fprintf(stderr, "Error binding CAN socket for '%s'", ifname);
    close(can_socket);
    can_socket = -1;
    return -1;
  }

  can_initialized = true;							/* 标记初始化完成 */
  return 0;											/* 成功返回 0 */
}

bool socketcan_is_initialized() { return can_initialized; }		/* 查询当前是否已初始化 */

uint8_t socketcan_get_last_dlc(void) { return can_last_dlc; }	/* 取出上一帧的真实数据长度 */

// Transmit a CAN message
int socketcan_transmit(uint32_t ID, uint8_t data[], uint8_t DLC) {
  if (!socketcan_is_initialized()) {				/* 懒初始化：第一次发送时自动打开套接字 */
    socketcan_setup(SOCKETCAN_IFNAME);
  }

  if (!can_initialized || can_socket < 0) {			/* 还是没打开（说明初始化失败） */
    return -1;
  }

  struct can_frame frame;							/* Linux 的 CAN 帧结构 */
  memset(&frame, 0, sizeof(frame));					/* 先清零，避免残留字节被发出去 */

  frame.can_id = ID | CAN_EFF_FLAG;					/* 加上"扩展帧"标志位，否则内核会当成 11 位标准帧 */
  frame.can_dlc = DLC;								/* 数据长度 */

  memcpy(frame.data, data, DLC > 8 ? 8 : DLC);		/* 最多拷 8 字节，防止越界 */

  int bytes_sent = write(can_socket, &frame, sizeof(struct can_frame));	/* 写 socket 就是"发报文" */

  return (bytes_sent == sizeof(frame)) ? 0 : -1;	/* 整帧写成功才算成功 */
}

// Receive a CAN message (non-blocking recommended)
int socketcan_receive(uint32_t *ID, uint8_t data[], bool *is_new_message) {
  if (!socketcan_is_initialized()) {				/* 懒初始化 */
    socketcan_setup(SOCKETCAN_IFNAME);
  }

  if (!can_initialized || can_socket < 0) {			/* 没打开成功 */
    *is_new_message = false;						/* 明确告诉上层"没收到" */
    return -1;
  }

  struct can_frame frame;							/* 接收缓冲 */
  ssize_t bytes_read = read(can_socket, &frame, sizeof(struct can_frame));	/* 读一帧；超时会返回 -1 */

  if (bytes_read < (ssize_t)sizeof(struct can_frame)) {	/* 没读满一帧：超时或出错 */
    *is_new_message = false;
    return -1;
  }

  // Extract the ID, masking out flags
  if (frame.can_id & CAN_EFF_FLAG) {				/* 判断是扩展帧还是标准帧 */
    *ID = frame.can_id & CAN_EFF_MASK; // 29-bit ID	/* 用 0x1FFFFFFF 掩掉标志位，只留 29 位 ID */
  } else {
    *ID = frame.can_id & CAN_SFF_MASK; // 11-bit ID	/* 标准帧只留 11 位 */
  }

  // Copy up to 8 bytes of data
  uint8_t len = (frame.can_dlc <= 8) ? frame.can_dlc : 8;	/* 防御性处理：DLC 理论上不会超过 8 */
  can_last_dlc = len;								/* 记下长度，TP 末包判断要用 */
  memcpy(data, frame.data, len);					/* 拷有效字节 */

  *is_new_message = true;							/* 确实收到了一帧 */
  return 0;
}