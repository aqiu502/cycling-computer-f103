#include "timebase.h"
#include "stm32f10x.h"

// 系统运行的毫秒计数，由 SysTick 中断更新。
volatile uint32_t system_millis = 0U;

/**
 * @brief 配置毫秒计时并解除全局中断屏蔽。
 */
void Timebase_Init(void) {
  // 根据当前时钟寄存器配置，更新系统时钟变量。
  SystemCoreClockUpdate();

  // 配置 SysTick 每 1 毫秒触发一次中断。
  if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
    // 配置失败时暂停在这里，避免使用错误的时间基准。
    while (1) {
    }
  }

  // 初始化完成后，解除 Bootloader 留下的全局中断屏蔽，让 CPU 能执行
  // SysTick_Handler()。
  __enable_irq();

}

/**
 * @brief SysTick 中断处理函数，每次中断记录 1 毫秒。
 */
void SysTick_Handler(void) { system_millis++; }
