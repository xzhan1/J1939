/*
 * Application_Layer.c
 *
 * 【回调注册】应用层收到标识类数据（软件标识/ECU 标识/自定义数据…）时，
 * 协议栈本身不知道你想怎么处理，就通过这个函数指针“叫一声”，你把处理逻辑挂上去即可。
 * 这一步是“协议栈”和“业务代码”之间的解耦点。
 */

#ifdef __cplusplus
extern "C" {																/* C++ 下按 C 规则链接 */
#endif

#include "Application_Layer.h"												/* 本层头文件 */

/* Callback functions */
void (*Callback_Function_Application)(SAE_Application_Info) = NULL;			/* 回调函数指针，默认 NULL；调用前一定要判空，否则会跑飞 */

void SAE_J1939_Set_Application_Callback_Function(							/* 注册回调函数 */
    void (*Callback_Function)(SAE_Application_Info)							/* 参数：符合这个原型的函数地址 */
) {
    Callback_Function_Application = Callback_Function;						/* 把用户函数记下来，之后收到数据就调用它 */
}

#ifdef __cplusplus
}
#endif