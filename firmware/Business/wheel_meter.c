#include "wheel_meter.h"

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
volatile RideSpeedResult wheel_speed = {0.0f, 0U};

// 最近一次接受有效车轮信号时的系统时间，单位：毫秒。
uint32_t wheel_last_accepted_ms = 0U;

// 台架观察用的累计距离，单位：毫米。
uint64_t wheel_distance_mm = 0U;

// 台架观察用的最高有效速度，单位：千米/小时。
volatile float wheel_max_speed_km_h = 0.0f;

/**
 * @brief 根据轮胎周长和周期计算车轮速度。
 * @param circumference_mm 轮胎周长，单位：毫米。
 * @param period_us 车轮周期，单位：微秒。
 * @return 速度结果，输入无效或超出范围时 valid 为 0。
 */
RideSpeedResult RideMeter_CalculateSpeed(uint32_t circumference_mm, uint32_t period_us)
{
    RideSpeedResult result = {0.0f, 0U}; // 默认无效，异常输入直接返回。
    if ((circumference_mm == 0U) || (period_us == 0U))
    {
        return result; // 周长不能为零，周期也不能作为零除数。
    }

    // 保留原有速度范围检查，先转为 64 位避免乘法提前溢出。
    uint64_t speed = ((uint64_t)circumference_mm * 100000U) / period_us;
    if (speed > UINT32_MAX)
    {
        return result; // 沿用原有以厘米/秒计的 32 位范围限制。
    }
    // 周长单位为毫米、周期单位为微秒：换算为千米/小时乘以 3600。
    result.speed_km_h = ((float)circumference_mm * 3600.0f) / (float)period_us;
    result.valid = 1U;
    return result;
}

/**
 * @brief 检查上次有效车轮信号是否已经超时。
 * @param current_millis 指向由 SysTick 更新的毫秒计数。
 */
void WheelMeter_CheckTimeout(const volatile uint32_t *current_millis) {
  // 已经收到过有效信号时，检查距离上次信号是否达到停车阈值。
  if ((wheel_has_last_capture == 1U) &&
      ((uint32_t)(*current_millis - wheel_last_accepted_ms) >=
       WHEEL_STOP_TIMEOUT_MS)) {
    // 超时后视为停车，速度为有效的 0。
    wheel_period_us = 0U;
    wheel_speed.speed_km_h = 0.0f;
    wheel_speed.valid = 1U;

    // 清除上次捕获状态：重新转动时，先等待两个新信号再计算周期。
    wheel_has_last_capture = 0U;
  }

}

/**
 * @brief 处理一次轮速捕获，更新速度和里程。
 * @param captured_ticks TIM2 锁存的计数值。
 * @param current_millis 指向由 SysTick 更新的毫秒计数。
 */
void WheelMeter_OnCapture(uint16_t captured_ticks, const volatile uint32_t *current_millis) {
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
          (wheel_speed.speed_km_h > wheel_max_speed_km_h)) {
          wheel_max_speed_km_h = wheel_speed.speed_km_h;
      }

    } else {
      // 第一个有效信号只能作为起点，还不能计算新周期。
      wheel_period_us = 0U;
      wheel_speed.speed_km_h = 0.0f;
      wheel_speed.valid = 0U;
    }

    // 计算完成后，本次捕获成为下一次计算的“上次捕获”。
    wheel_last_accepted_ticks = captured_ticks;
    wheel_has_last_capture = 1U;
    wheel_valid_count++;

    // 每接受一次有效车轮信号，累计一个轮胎周长，放在消抖处理后边。
    wheel_distance_mm += WHEEL_CIRCUMFERENCE_MM;

    // 记下本次有效信号被主循环处理时的系统时间。
    wheel_last_accepted_ms = *current_millis;
  }
}
