/*
 * Structs.h
 *
 *  Created on: 14 juli 2021
 *      Author: Daniel Mårtensson
 *
 * 【这个文件是什么】整个协议栈的“数据字典”。J1939 收到一帧 CAN 报文后，
 * 会被解析并放进这里的某个结构体；要发报文时，也是先填好结构体再交给发送函数。
 * 想读懂协议栈，先把这个文件里每个字段的含义搞清楚，后面所有 .c 文件都只是在填这些字段。
 *
 * 【命名规律】
 *   from_other_ecu_xxx  : 从别的 ECU 收来的数据（接收缓存）
 *   this_ecu_xxx        : 本机准备发出去的数据（发送缓存）
 *   this_xxx            : 本机自身的配置信息（如本机地址、本机名称）
 *
 * 【一个 J1939 报文长什么样】
 *   CAN 扩展帧 ID(29 位) = 优先级(3) + 保留位(1) + 数据页(1) + PDU格式(8) + PDU特定(8) + 源地址(8)
 *   数据场 = 最多 8 字节；超过 8 字节的数据要靠 J1939-21 的传输协议(TP)分包发送。
 */

#ifndef OPEN_SAE_J1939_OPEN_SAE_J1939_STRUCTS_H_
#define OPEN_SAE_J1939_OPEN_SAE_J1939_STRUCTS_H_

 /* For the C89 standard ints */
#include "C89_Library.h"								/* 引入 uint8_t / uint32_t / bool 等定长类型定义（C89 没有 stdint.h） */

/* For the C++ standard ints */
#ifdef __cplusplus
#include <cstdint>										/* 用 C++ 编译器编译时，可能还需要 C++ 自己的定长整型 */
#endif

/* This text name follows 8.3 filename standard - Important if you want to save to SD card */
#define INFORMATION_THIS_ECU "ECUINFO.TXT"				/* 本机信息落盘的文件名；8.3 短文件名格式，兼容 FAT 文件系统/SD 卡 */

/* This is the maximum size for transferring data and these can be changed on your own interest */
#define MAX_TP_DT 1785U									/* TP 传输协议单次连接最多能传 1785 字节（255 包 × 7 字节有效数据） */
#define MAX_IDENTIFICATION 30U							/* 软件/ECU/部件标识里每个字段的最大长度，按需可改大 */
#define MAX_DM_FIELD 10U								/* 一帧 DM1/DM2 里最多能放的故障码个数（8 字节数据场扣掉 2 字节灯状态后最多 6 个，留了余量） */
#define MAX_VEHICLE_IDENTIFICATION 17U					/* VIN 车架号固定 17 位 ASCII */
#ifndef MAX_PROPRIETARY_A
#define MAX_PROPRIETARY_A 15U							/* 厂商自定义 A 类数据最大长度；允许被编译参数 -DMAX_PROPRIETARY_A 覆盖 */
#endif
#ifndef MAX_PROPRIETARY_B
#define MAX_PROPRIETARY_B 60U							/* 厂商自定义 B 类数据最大长度；同样允许外部覆盖 */
#endif
#ifndef MAX_PROPRIETARY_B_PGNS
#define MAX_PROPRIETARY_B_PGNS 2U						/* 本 ECU 关注的 B 类 PGN 个数上限；不用 B 类时设成 0 可省内存 */
#endif

/* PGN: 0x00E800 - Storing the Acknowledgement from the reading process */
struct Acknowledgement {								/* 应答帧 ACK（PGN 0xE800）：对“请求”或“传输”的正式回复，说明对方是接受、拒绝还是忙 */
	uint8_t control_byte;								/* 控制字节：0=接受 1=拒绝 2=暂不能响应 3=拒绝访问…… 详见 Enum_Control_Byte.h */
	uint8_t group_function_value;						/* 组功能值：具体说明控制字节的原因，例如超时、地址不支持，见 Enum_Group_Function_Value.h */
	uint8_t address;									/* 被应答的那个目标地址（通常是请求的发起方） */
	uint32_t PGN_of_requested_info;						/* 本次应答针对的是哪个 PGN，例如 0xFEDA */
	uint8_t from_ecu_address;							/* 这一帧真正的源地址，方便判断是谁回的话 */
};

/* PGN: 0x00EC00 - Storing the Transport Protocol Connection Management from the reading process */
struct TP_CM {											/* 连接管理帧 TP.CM（PGN 0xEC00）：多帧传输的“总控”，负责协商发多少包、什么时候发 */
	/* General */
	uint8_t control_byte;								/* 控制字节：16=RTS 请求发送 17=CTS 允许发送 19=EOM_ACK 确认收完 32=BAM 广播 255=ABORT 中止 */
	bool previous_sequence_numbers[256];				/* 记录哪些包序号已收到，防止重复包/乱序包；下标就是包序号 1~255 */

	/* RTS */
	uint16_t total_message_size_being_transmitted;		/* 要发送的整条消息总字节数，合法范围 9~1785 */
	uint8_t number_of_packages_being_transmitted;		/* 一共要发多少个数据包；1785/7=255，所以最大 255 包 */

	/* CTS */
	uint8_t number_of_packets_to_be_transmitted;		/* 接收方这次允许发送方连续发几包（流控窗口） */
	uint8_t next_packet_number_transmitted;				/* 接收方要求下一包从第几号开始发 */

	/* EOM */
	uint16_t total_number_of_bytes_received;			/* 接收侧统计：已经收到的总字节数 */
	uint8_t total_number_of_packages_received;			/* 接收侧统计：已经收到的总包数 */

	/* Abort */
	uint8_t connecting_abort_reason;					/* 中止原因码，见 Enum_Abort_Reason.h（如超时、资源忙、数据错误） */
	uint8_t connecting_abort_sender;					/* 是谁发起的中止，见 Enum_Abort_Sender.h */

	/* General */
	uint32_t PGN_of_the_packeted_message;				/* 这些包拼起来之后属于哪个 PGN，例如 0xFEDA */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00EB00 - Storing the Transport Protocol Data Transfer from the reading process */
struct TP_DT {											/* 数据传输帧 TP.DT（PGN 0xEB00）：真正装数据的分包，每包 1 字节序号 + 7 字节数据 */
	uint8_t sequence_number;							/* 包序号，从 1 开始递增；等于总包数时说明这是最后一包 */
	uint8_t data[MAX_TP_DT];							/* 存放拼装好的完整数据；接收时当缓冲区，发送时当数据来源 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00EE00 - Storing the Address claimed from the reading process */
struct Name {											/* 名称 NAME（PGN 0xEE00）：每个 ECU 的 64 位“身份证”，地址声明时广播出去，位数越低优先级越高 */
	uint32_t identity_number;							/* 21 位，ECU 唯一编号（通常是序列号），0~2097151 */
	uint16_t manufacturer_code;							/* 11 位，制造商代码，由 SAE 分配，0~2047 */
	uint8_t function_instance;							/* 5 位，同一功能下的第几个实例，0~31 */
	uint8_t ECU_instance;								/* 3 位，同一个 ECU 集群里的第几个单元，0~7 */
	uint8_t function;									/* 8 位，ECU 的功能（如发动机、变速箱、制动），0~255 */
	uint8_t vehicle_system;								/* 7 位，ECU 所在的车辆系统，0~127 */
	uint8_t arbitrary_address_capable;					/* 1 位，地址冲突时是否允许自动改用别的地址，0=不允许 1=允许 */
	uint8_t industry_group;								/* 3 位，所属行业组（0=道路车辆 1=农业机械 2=工程机械…），0~7 */
	uint8_t vehicle_system_instance;					/* 4 位，车辆系统实例号，0~15 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00EF00 - Proprietary A where the data is manufacturer specific */
typedef struct Proprietary_A {							/* 厂商自定义 A（PGN 0xEF00）：点对点发送，内容厂家自己定义，协议栈只负责搬运 */
	uint16_t total_bytes;								/* 本次数据的实际长度 */
	uint8_t data[MAX_PROPRIETARY_A];					/* 数据本体，长度上限由 MAX_PROPRIETARY_A 决定 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
} Proprietary_A;

/* PGN: 0x00FF00 <-> 0x00FFFF - Proprietary B PGN range, where the data is manufacturer specific */
typedef struct Proprietary_B {							/* 厂商自定义 B（PGN 0xFF00~0xFFFF）：广播式，每个 PGN 含义由厂家约定 */
	uint32_t pgn;										/* 本条记录对应哪个具体的 B 类 PGN；不填就无法收发 */
	uint16_t total_bytes;								/* 本次数据的实际长度 */
	uint8_t data[MAX_PROPRIETARY_B];					/* 数据本体，长度上限由 MAX_PROPRIETARY_B 决定 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
} Proprietary_B;

/* This struct holds manufacturer specific data */
struct Proprietary {									/* A 类只有一份，B 类可以有多份（不同的 PGN），打包在一起方便整体清零和传参 */
	struct Proprietary_A proprietary_A;					/* 最近一次收到的 A 类数据 */
	struct Proprietary_B proprietary_B[MAX_PROPRIETARY_B_PGNS];	/* 关注的若干个 B 类 PGN 的数据 */
};

/* PGN: 0x00FECA - Storing the DM1 Active diagnostic trouble codes from the reading process */
struct DM1 {											/* DM1（PGN 0xFECA）：当前活动故障码，仪表盘上亮灯就靠它，1 秒广播一次 */
	/* These are SAE lamps can have 1 = ON and 0 = OFF */
	uint8_t SAE_lamp_status_malfunction_indicator;		/* 故障指示灯 MIL：1=点亮 0=熄灭 */
	uint8_t SAE_lamp_status_red_stop;					/* 红色停车灯：1=点亮 0=熄灭，最高严重级别 */
	uint8_t SAE_lamp_status_amber_warning;				/* 黄色警告灯：1=点亮 0=熄灭 */
	uint8_t SAE_lamp_status_protect_lamp;				/* 保护灯：1=点亮 0=熄灭 */
	uint8_t SAE_flash_lamp_malfunction_indicator;		/* 故障灯是否闪烁：1=闪 0=不闪 */
	uint8_t SAE_flash_lamp_red_stop;					/* 红色停车灯是否闪烁 */
	uint8_t SAE_flash_lamp_amber_warning;				/* 黄色警告灯是否闪烁 */
	uint8_t SAE_flash_lamp_protect_lamp;				/* 保护灯是否闪烁 */

	/* Fault location, problem and codes */
	uint32_t SPN [MAX_DM_FIELD];						/* SPN：出问题的部件/参数编号（如 0x64 = 机油压力），一个故障由 SPN+FMI 共同定位 */
	uint8_t FMI [MAX_DM_FIELD];							/* FMI：故障类型（如 3=电压过高 4=电压过低），见 Enum_DM1_DM2.h 的 FMI_ 开头的枚举 */
	uint8_t SPN_conversion_method [MAX_DM_FIELD];		/* SPN 换算方法：1=按新版方法换算；0=旧版三种方法之一，具体哪一种要问厂家 */
	uint8_t occurrence_count [MAX_DM_FIELD];			/* 发生次数：故障每从“不活动”变“活动”加 1，超过 126 后固定为 126 */
	uint8_t from_ecu_address [MAX_DM_FIELD];			/* 这个故障码是哪个 ECU 报的，便于多 ECU 系统里溯源 */
};

/* PGN: 0x00D800 - Storing the DM15 response from the reading process */
struct DM15 {											/* DM15（PGN 0xD800）：对 DM14“内存读写请求”的应答，告诉你能不能读、长度多少、要不要输入密钥 */
	uint16_t number_of_allowed_bytes;					/* 允许读/写的字节数，0~255（字段是 16 位，但标准只用到 8 位） */
	uint8_t status;										/* 应答状态：0=允许 1=忙 2=拒绝 3=需要密钥 4=密钥正确…… */
	uint32_t EDC_parameter;								/* EDC 参数：指向被操作的存储区/参数编号 */
	uint8_t EDCP_extention;								/* EDC 扩展字节：说明 EDC_parameter 应被理解成状态码还是错误码 */
	uint16_t seed;										/* 密钥种子：status=3(需要密钥) 时，用它对种子做运算算出密钥再发 DM14 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00D700 - Storing the DM16 binary data transfer from the reading process */
struct DM16 {											/* DM16（PGN 0xD700）：内存读写时搬运二进制数据块的载体 */
	uint8_t number_of_occurences;						/* 本次传了多少字节的二进制数据 */
	uint8_t raw_binary_data[255];						/* 数据本体，最大 255 字节 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* Storing the error codes from the reading process */
struct DM {												/* 诊断相关的接收缓存汇总，一个成员对应一种 DM 报文 */
	uint8_t errors_dm1_active;							/* 当前 DM1 里一共有几个活动故障 */
	uint8_t errors_dm2_active;							/* 当前 DM2 里一共有几个历史故障 */
	struct DM1 dm1;										/* 最近一帧 DM1 的内容（一帧最多几个故障，多的会分帧） */
	struct DM1 dm2;										/* 最近一帧 DM2 的内容（DM2 是已消失的历史故障） */
	struct DM15 dm15;									/* 最近一次 DM15 应答 */
	struct DM16 dm16;									/* 最近一次 DM16 数据块 */
	/* Add more DM here */
};

/* PGN: 0x00FEDA - Storing the software identification from the reading process */
typedef struct Software_identification {				/* 软件标识（PGN 0xFEDA）：软件版本号字符串，常用 ASCII */
	uint8_t number_of_fields;							/* 实际有效的字节数，后面数组里超过这个长度的内容是无效的 */
	uint8_t identifications[MAX_IDENTIFICATION];		/* 软件标识内容，通常直接当字符串打印 */
	uint8_t from_ecu_address;							/* 这份数据来自哪个 ECU */
} Software_identification;

/* PGN: 0x00FDC5 - Storing the ECU identification from the reading process */
typedef struct ECU_identification {						/* ECU 标识（PGN 0xFDC5）：4 个用 '*' 分隔的 ASCII 字段拼在一起 */
	uint8_t length_of_each_field;						/* 每个字段的长度；这是本库为了方便使用额外加的，标准里没有 */
	uint8_t ecu_part_number[MAX_IDENTIFICATION];		/* 零件号 */
	uint8_t ecu_serial_number[MAX_IDENTIFICATION];		/* 序列号 */
	uint8_t ecu_location[MAX_IDENTIFICATION];			/* 安装位置 */
	uint8_t ecu_type[MAX_IDENTIFICATION];				/* ECU 类型 */
	uint8_t from_ecu_address;							/* 这份数据来自哪个 ECU */
} ECU_identification;

/* PGN: 0x00FEEB - Storing the component identification from the reading process */
typedef struct Component_identification {				/* 部件标识（PGN 0xFEEB）：同样是 4 个 '*' 分隔字段 */
	uint8_t length_of_each_field;						/* 每个字段的长度（本库自加的辅助字段） */
	uint8_t component_product_date[MAX_IDENTIFICATION];	/* 生产日期 */
	uint8_t component_model_name[MAX_IDENTIFICATION];	/* 型号名称 */
	uint8_t component_serial_number[MAX_IDENTIFICATION];/* 序列号 */
	uint8_t component_unit_name[MAX_IDENTIFICATION];	/* 部件名称 */
	uint8_t from_ecu_address;							/* 这份数据来自哪个 ECU */
} Component_identification;

/* This struct is used to contain the vehicle's own information */
typedef struct Vehicle_Identification {					/* 车辆识别信息：VIN 车架号 */
	uint8_t length_of_vin;								/* VIN 实际长度，标准固定 17，但这里留了变量方便调试 */
	uint8_t vin[MAX_VEHICLE_IDENTIFICATION];			/* 17 位 ASCII 车架号 */
} Vehicle_identification;

/* Storing the identifications from the reading process */
struct Identifications {								/* 把 4 种标识打包，本机配置和接收缓存都用它，省得到处传 4 个参数 */
	struct Software_identification software_identification;	/* 软件标识 */
	struct ECU_identification ecu_identification;		/* ECU 标识 */
	struct Component_identification component_identification;	/* 部件标识 */
	struct Vehicle_Identification vehicle_identification;	/* VIN */
};

/* PGN: 0x00FE30 (65072) to 0x00FE3F (65087) */
struct Auxiliary_valve_command {						/* ISO 11783-7 辅助阀指令：给液压阀下命令（农机/工程机械常用） */
	uint8_t standard_flow;								/* 标准流量指令，0=不动作，越大开度越大 */
	uint8_t fail_safe_mode;								/* 失效安全模式：出故障时阀是否回中位 */
	uint8_t	valve_state;								/* 阀状态：缩回/伸出/中位/初始化/错误，见 Enum_Valves.h */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00FE10 (65040) to 0x00FE1F (65055) */
struct Auxiliary_valve_estimated_flow {					/* 辅助阀预计流量：阀自己估出来“我大概流了多少油”，反馈给上位机 */
	uint8_t extend_estimated_flow_standard;				/* 伸出方向的预计流量 */
	uint8_t retract_estimated_flow_standard;			/* 缩回方向的预计流量 */
	uint8_t valve_state;								/* 当前阀状态 */
	uint8_t fail_safe_mode;								/* 当前使用的失效安全模式 */
	uint8_t limit;										/* 限制码：说明流量受什么限制（如压力限制、流量限制） */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00C400 (50176) */
struct General_purpose_valve_command {					/* 通用阀指令：比辅助阀多了 16 位扩展流量字段 */
	uint8_t standard_flow;								/* 标准流量指令 */
	uint8_t fail_safe_mode;								/* 失效安全模式 */
	uint8_t	valve_state;								/* 阀状态 */
	uint16_t extended_flow;								/* 扩展流量指令，精度更高/量程更大 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00C600 (50688) */
struct General_purpose_valve_estimated_flow {			/* 通用阀预计流量：标准流量 + 扩展流量两套反馈 */
	uint8_t extend_estimated_flow_standard;				/* 伸出方向标准流量 */
	uint8_t retract_estimated_flow_standard;			/* 缩回方向标准流量 */
	uint8_t valve_state;								/* 阀状态 */
	uint8_t fail_safe_mode;								/* 失效安全模式 */
	uint8_t limit;										/* 限制码 */
	uint16_t extend_estimated_flow_extended;			/* 伸出方向扩展流量 */
	uint16_t retract_estimated_flow_extended;			/* 缩回方向扩展流量 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* PGN: 0x00FF20 (65312) to 0x00FF2F (65327) */
struct Auxiliary_valve_measured_position {				/* 辅助阀实测位置：阀芯到底伸到哪了，用于闭环控制 */
	uint16_t measured_position_percent;					/* 以百分比表示的位置 */
	uint8_t valve_state;								/* 阀状态 */
	uint16_t measured_position_micrometer;				/* 以微米表示的绝对位置 */
	uint8_t from_ecu_address;							/* 这一帧的源地址 */
};

/* This struct is used for save information and load information from hard drive/SD-card/flash etc. due to the large size of J1939 */
typedef struct {										/* 本机需要掉电保存的信息：J1939 结构体太大，只存这几个关键字段就够恢复现场 */
	struct Name this_name;								/* 本机的 64 位 NAME（地址声明时要用，必须保存） */
	uint8_t this_ECU_address;							/* 本机当前使用的地址 */
	struct Identifications this_identifications;		/* 本机的软件/ECU/部件标识 */
	struct Vehicle_Identification this_vehicle_identification;	/* 本机的 VIN */
} Information_this_ECU;

/* This struct is used for handling J1939 information */
typedef struct {										/* ★ 核心结构体：一个 J1939 实例 = 一个 ECU 的全部上下文，函数都围绕它传参 */
	/* Latest CAN message */
	uint32_t ID;										/* 最近一次收发/解析的 29 位扩展 CAN ID */
	uint8_t data[8];									/* 最近一次收发/解析的 8 字节数据场 */
	bool ID_and_data_is_updated;						/* 有新的 ID/数据写入时置 true，上层（如 C++ 界面）据此判断要不要刷新 */

	/* Store addresses of ECU */
	uint8_t number_of_other_ECU;						/* 总线上已发现的其他 ECU 个数 */
	uint8_t number_of_cannot_claim_address;				/* 地址声明失败（无人应答或冲突未解决）的 ECU 个数 */
	uint8_t other_ECU_address[255];						/* 其他 ECU 的地址表，下标 0~254；0xFF 表示该位置为空，不是真实地址 */

	/* Temporary store the information from the reading process - SAE J1939 */
	struct Name from_other_ecu_name;					/* 收到的 NAME（地址声明） */
	struct Acknowledgement from_other_ecu_acknowledgement;	/* 收到的 ACK */
	struct TP_CM from_other_ecu_tp_cm;					/* 收到的 TP.CM */
	struct TP_DT from_other_ecu_tp_dt;					/* 收到的 TP.DT（含拼好的大数据） */
	struct DM from_other_ecu_dm;						/* 收到的诊断报文 */
	struct Identifications from_other_ecu_identifications;	/* 收到的各类标识 */
	struct Proprietary from_other_ecu_proprietary;		/* 收到的厂商自定义数据 */

	/* Temporary hold this values for this ECU when we are going to send data */
	struct TP_CM this_ecu_tp_cm;						/* 本机作为发送方/接收方时，TP 协商过程的中间状态 */
	struct TP_DT this_ecu_tp_dt;						/* 本机准备发送的大数据（发送缓冲区） */

	/* Temporary store the valve information from the reading process - ISO 11783-7 */
	struct Auxiliary_valve_estimated_flow from_other_ecu_auxiliary_valve_estimated_flow[16];	/* 最多 16 个辅助阀的预计流量（ISO 11783 一个阀组最多 16 个阀） */
	struct Auxiliary_valve_measured_position from_other_ecu_auxiliary_valve_measured_position[16];	/* 最多 16 个辅助阀的实测位置 */
	struct General_purpose_valve_estimated_flow from_other_ecu_general_purpose_valve_estimated_flow;	/* 通用阀预计流量 */
	struct Auxiliary_valve_command from_other_ecu_auxiliary_valve_command[16];	/* 收到的 16 个辅助阀指令 */
	struct General_purpose_valve_command from_other_ecu_general_purpose_valve_command;	/* 收到的通用阀指令 */

	/* For ID information about this ECU - SAE J1939 */
	Information_this_ECU information_this_ECU;			/* 本机身份信息（地址、NAME、标识、VIN） */
	struct DM this_dm;									/* 本机要上报的诊断故障（DM1/DM2 的发送源） */
	struct Proprietary this_proprietary;				/* 本机要发送的厂商自定义数据 */

	/* For valve information about this ECU - ISO 11783-7 */
	struct Auxiliary_valve_estimated_flow this_auxiliary_valve_estimated_flow[16];	/* 本机 16 个辅助阀的预计流量（准备上报） */
	struct Auxiliary_valve_measured_position this_auxiliary_valve_measured_position[16];	/* 本机 16 个辅助阀的实测位置（准备上报） */
	struct General_purpose_valve_estimated_flow this_general_purpose_valve_estimated_flow;	/* 本机通用阀预计流量（准备上报） */

} J1939;

/* Enum for SAE J1939 application information */
typedef enum {											/* 回调函数里用来告诉上层“这次收到的是哪种应用层数据” */
  IDENTIFICATION_SOFTWARE,								/* 软件标识 0xFEDA */
  IDENTIFICATION_ECU,									/* ECU 标识 0xFDC5 */
  IDENTIFICATION_COMPONENT,								/* 部件标识 0xFEEB */
  PROPRIETARY_A,										/* 厂商自定义 A 0xEF00 */
  PROPRIETARY_B											/* 厂商自定义 B 0xFF00~0xFFFF */
} SAE_Application_Info_Type;

/* This struct is used to signal application information sent from another ECU over SAE J1939 */
typedef struct{											/* 应用层回调的统一载体：一个类型标志 + 一个联合体指针，指向对应结构体 */
  SAE_Application_Info_Type type;						/* 当前联合体里是哪一种数据，必须先看它再取指针 */
  union {												/* 匿名联合体，用起来就像结构体的成员，省一层点号 */
    Software_identification *software_identification;	/* 指向软件标识数据的指针（不拷贝数据，只是引用） */
    ECU_identification *ecu_identification;				/* 指向 ECU 标识数据的指针 */
    Component_identification *component_identification;	/* 指向部件标识数据的指针 */
    Proprietary_A *proprietary_a;						/* 指向自定义 A 数据的指针 */
    Proprietary_B *proprietary_b;						/* 指向自定义 B 数据的指针 */
  };
} SAE_Application_Info;

#endif /* OPEN_SAE_J1939_OPEN_SAE_J1939_STRUCTS_H_ */