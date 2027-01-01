#ifndef WHEEL_METER_H
#define WHEEL_METER_H

#include <stdint.h>

/**
 * @brief 检查上次有效车轮信号是否已经超时。
 * @param current_millis 指向由 SysTick 更新的毫秒计数。
 */
void WheelMeter_CheckTimeout(const volatile uint32_t *current_millis);

/**
 * @brief 处理一次轮速捕获，更新速度和里程。
 * @param captured_ticks TIM2 锁存的计数值。
 * @param current_millis 指向由 SysTick 更新的毫秒计数。
 */
void WheelMeter_OnCapture(uint16_t captured_ticks, const volatile uint32_t *current_millis);

#endif
