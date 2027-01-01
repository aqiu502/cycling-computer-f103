#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

// 系统运行的毫秒计数，由 SysTick 中断更新。
extern volatile uint32_t system_millis;

/**
 * @brief 配置毫秒计时并解除全局中断屏蔽。
 */
void Timebase_Init(void);

#endif
