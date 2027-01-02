#ifndef CADENCE_METER_H
#define CADENCE_METER_H

#include <stdint.h>

// 踏频计算结果；仅当 valid 为 1 时，cadence_rpm 才是有效踏频。
typedef struct {
  uint32_t cadence_rpm; // 每分钟转数，小数部分暂时向下取整。
  uint8_t valid;        // 1 表示有效，0 表示暂时没有有效结果。
} CadenceResult;



/**
 * @brief 根据曲柄转一圈的时间计算踏频。
 * @param period_us 一圈的周期，单位为微秒。
 * @return 踏频结果；周期为 0 时返回无效结果。
 */
CadenceResult CadenceMeter_Calculate(uint32_t period_us);

/**
 * @brief 处理一次曲柄捕获，必要时(获得两次有效值开始)更新踏频。
 * @param captured_ticks TIM2 通道 2 锁存的计数值。
 * @param observed_ms 处理中断时记录的毫秒时间。
 */
void CadenceMeter_OnCapture(uint16_t captured_ticks, uint32_t observed_ms);


/**
 * @brief 检查是否长时间没有有效曲柄信号。
 * @param now_ms 当前要检查的毫秒时间。
 */
void CadenceMeter_CheckTimeout(uint32_t now_ms);

#endif