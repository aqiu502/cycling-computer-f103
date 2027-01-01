#include "pulse_capture.h"
#include "ride_meter.h"
#include "stm32f10x.h"

// 台架消抖试验值：20 格 × 100 微秒/格 = 2 毫秒。
#define WHEEL_DEBOUNCE_TICKS (20U)
// 台架测试用轮胎周长；装车后需要按实际测量值设置。
#define WHEEL_CIRCUMFERENCE_MM (2115U)

// 当前 TIM2 配置下，每个计数格对应 100 微秒。
#define WHEEL_TIMER_TICK_US (100U)

// 超过这个时间没有有效车轮信号，就认为车轮已停止。
#define WHEEL_STOP_TIMEOUT_MS (3000U)

// 最近一次读取到的 TIM2 捕获值。
volatile uint16_t wheel_capture_ticks = 0U;
// App 成功读取到捕获值的次数。
volatile uint32_t wheel_capture_count = 0U;

// 通过消抖判断的有效脉冲次数。
volatile uint32_t wheel_valid_count = 0U;
// 上一次被接受的捕获值。
uint16_t wheel_last_accepted_ticks = 0U;
// 是否已经接受过第一个捕获值：0 表示没有，1 表示有。
uint8_t wheel_has_last_capture = 0U;

// 最近一次计算出的一圈周期，单位：微秒。
volatile uint32_t wheel_period_us = 0U;
// 最近一次的速度结果；初始时速度无效。
volatile RideSpeedResult wheel_speed = {0U, 0U};

// 系统运行的毫秒计数，由 SysTick 中断更新。
volatile uint32_t system_millis = 0U;
// 最近一次接受有效车轮信号时的系统时间，单位：毫秒。
uint32_t wheel_last_accepted_ms = 0U;

// 台架观察用的累计距离，单位：毫米。
uint64_t wheel_distance_mm = 0U;

// 台架观察用的最高有效速度，单位：厘米/秒。
volatile uint32_t wheel_max_speed_cm_s = 0U;

int main(void) {
  // 配置 PA0 和 TIM2，准备采集轮速信号。
  PulseCapture_Init();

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

  while (1) {
    uint16_t captured_ticks;

    // 已经收到过有效信号时，检查距离上次信号是否达到停车阈值。
    if ((wheel_has_last_capture == 1U) &&
        ((uint32_t)(system_millis - wheel_last_accepted_ms) >=
         WHEEL_STOP_TIMEOUT_MS)) {
      // 超时后视为停车，速度为有效的 0。
      wheel_period_us = 0U;
      wheel_speed.speed_cm_s = 0U;
      wheel_speed.valid = 1U;

      // 清除上次捕获状态：重新转动时，先等待两个新信号再计算周期。
      wheel_has_last_capture = 0U;
    }

    // 有新捕获值时，保存数值并增加读取次数。
    if (PulseCapture_TryReadWheel(&captured_ticks) == 1U) {
      wheel_capture_ticks = captured_ticks;
      wheel_capture_count++;

      // 第一次捕获直接接受；之后要与上一次有效捕获相隔足够时间。
      if ((wheel_has_last_capture == 0U) ||
          ((uint16_t)(captured_ticks - wheel_last_accepted_ticks) >=
           WHEEL_DEBOUNCE_TICKS)) {

        // 已有上一次有效脉冲时，才能计算两次之间的周期。
        if (wheel_has_last_capture == 1U) {
          uint16_t period_ticks;
          uint32_t period_us;

          // 先计算计数格数差，再换算为微秒。
          period_ticks = (uint16_t)(captured_ticks - wheel_last_accepted_ticks);
          period_us = (uint32_t)period_ticks * WHEEL_TIMER_TICK_US;

          // 保存周期，并调用已有函数计算速度。
          wheel_period_us = period_us;
          wheel_speed =
              RideMeter_CalculateSpeed(WHEEL_CIRCUMFERENCE_MM, period_us);

          // 只用有效速度更新最高速度。
          if ((wheel_speed.valid == 1U) &&
              (wheel_speed.speed_cm_s > wheel_max_speed_cm_s)) {
              wheel_max_speed_cm_s = wheel_speed.speed_cm_s;
          }

        } else {
          // 第一个有效信号只能作为起点，还不能计算新周期。
          wheel_period_us = 0U;
          wheel_speed.speed_cm_s = 0U;
          wheel_speed.valid = 0U;
        }

        // 计算完成后，本次捕获成为下一次计算的“上次捕获”。
        wheel_last_accepted_ticks = captured_ticks;
        wheel_has_last_capture = 1U;
        wheel_valid_count++;

        // 每接受一次有效车轮信号，累计一个轮胎周长，放在消抖处理后边。
        wheel_distance_mm += WHEEL_CIRCUMFERENCE_MM;

        // 记下本次有效信号被主循环处理时的系统时间。
        wheel_last_accepted_ms = system_millis;
      }
    }
  }
}

/**
 * @brief SysTick 中断处理函数，每次中断记录 1 毫秒。
 */
void SysTick_Handler(void) { system_millis++; }
