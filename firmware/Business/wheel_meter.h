#ifndef WHEEL_METER_H
#define WHEEL_METER_H

#include <stdint.h>

// 轮速计算结果。仅当 valid 为 1 时，speed_km_h 才是有效速度。
typedef struct
{
    float speed_km_h;    // 千米/小时，保留小数。
    uint8_t valid;       // 1 为有效，0 为输入或结果无效。
} RideSpeedResult;

/**
 * @brief 根据轮胎周长和周期计算车轮速度。
 * @param circumference_mm 轮胎周长，单位：毫米。
 * @param period_us 车轮周期，单位：微秒。
 * @return 速度结果，输入无效或超出范围时 valid 为 0。
 */
RideSpeedResult RideMeter_CalculateSpeed(uint32_t circumference_mm, uint32_t period_us);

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
