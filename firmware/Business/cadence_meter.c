#include "cadence_meter.h"

// 暂用与轮速相同的参数，后续通过踏频实测调整。
#define CRANK_DEBOUNCE_TICKS (20U)
#define CRANK_TIMER_TICK_US (100U)
#define CRANK_STOP_TIMEOUT_MS (3000U)

// 台架观察用：最近一次曲柄周期和踏频结果。
volatile uint32_t crank_period_us = 0U;
volatile CadenceResult crank_cadence = {0U, 0U};

// 上一次通过消抖的曲柄捕获值。
static uint16_t crank_last_accepted_ticks = 0U;

// 是否已经有上一次有效捕获：0 表示没有，1 表示有。
static uint8_t crank_has_last_capture = 0U;

// 上一次有效曲柄信号的毫秒时间。
static uint32_t crank_last_accepted_ms = 0U;



/**
 * @brief 根据曲柄转一圈的时间计算踏频。
 * @param period_us 一圈的周期，单位为微秒。
 * @return 踏频结果；周期为 0 时返回无效结果。
 */
CadenceResult CadenceMeter_Calculate(uint32_t period_us) {
  // 默认结果无效；周期为 0 时不能作为除数。
  CadenceResult result = {0U, 0U};

  if (period_us == 0U) {
    return result;
  }

  // 一分钟有 60000000 微秒，整数除法会舍去小数部分。
  result.cadence_rpm = 60000000U / period_us;
  result.valid = 1U;

  return result;
}




/**
 * @brief 检查是否长时间没有有效曲柄信号。
 * @param now_ms 当前要检查的毫秒时间。
 */
void CadenceMeter_CheckTimeout(uint32_t now_ms) {
  // 已有有效信号时，才检查距离上次信号过去了多久。
  if ((crank_has_last_capture == 1U) &&
      ((uint32_t)(now_ms - crank_last_accepted_ms) >= CRANK_STOP_TIMEOUT_MS)) {
    // 超时后认为已停踩，踏频为有效的 0。
    crank_period_us = 0U;
    crank_cadence.cadence_rpm = 0U;
    crank_cadence.valid = 1U;

    // 再次踩踏时，先用新信号建立周期起点。
    crank_has_last_capture = 0U;
  }
}




/**
 * @brief 处理一次曲柄捕获，必要时更新踏频。
 * @param captured_ticks TIM2 通道 2 锁存的计数值。
 * @param observed_ms 处理中断时记录的毫秒时间。
 */
void CadenceMeter_OnCapture(uint16_t captured_ticks, uint32_t observed_ms) {
  // 先按捕获记录的时间检查是否需要重新建立起点。
  CadenceMeter_CheckTimeout(observed_ms);

  // 已有起点时，过滤距离上次有效捕获过近的信号。
  if ((crank_has_last_capture == 1U) &&
      ((uint16_t)(captured_ticks - crank_last_accepted_ticks) <
       CRANK_DEBOUNCE_TICKS)) {
    return;
  }

  if (crank_has_last_capture == 1U) {
    // 两次有效捕获的计数差，转换为一圈周期。
    uint16_t period_ticks =
        (uint16_t)(captured_ticks - crank_last_accepted_ticks);

    crank_period_us = (uint32_t)period_ticks * CRANK_TIMER_TICK_US;
    crank_cadence = CadenceMeter_Calculate(crank_period_us);
  } else {
    // 第一个有效信号只建立起点，暂时没有有效踏频。
    crank_period_us = 0U;
    crank_cadence.cadence_rpm = 0U;
    crank_cadence.valid = 0U;
  }

  // 本次有效信号成为下一次计算的起点。
  crank_last_accepted_ticks = captured_ticks;
  crank_last_accepted_ms = observed_ms;
  crank_has_last_capture = 1U;
}