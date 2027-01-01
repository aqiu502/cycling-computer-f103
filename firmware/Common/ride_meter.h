#ifndef RIDE_METER_H
#define RIDE_METER_H

#include <stdint.h>

// 轮速计算结果。 仅当 valid 为 1 时，speed_cm_s 才是有效速度。
typedef struct
{
    uint32_t speed_cm_s; // 厘米/秒，小数部分向下取整。
    uint8_t valid;       // 1 为有效，0 为输入或结果无效。
} RideSpeedResult;

/* 根据轮胎周长（毫米）和一圈用时（微秒）计算速度。 */
RideSpeedResult RideMeter_CalculateSpeed(uint32_t circumference_mm, uint32_t period_us);

#endif
