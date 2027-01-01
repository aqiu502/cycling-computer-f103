#include "ride_meter.h"
#include <stdint.h>

/**
 * @brief 接受轮胎周长、车轮转一圈的时间，返回速度结构体
 * 
 * @param circumference_mm 
 * @param period_us 
 * @return RideSpeedResult 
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
        return result; // 输出字段放不下时，避免截断成错误速度。
    }
    // 周长单位为毫米、周期单位为微秒：换算为千米/小时乘以 3600。
    result.speed_km_h = ((float)circumference_mm * 3600.0f) / (float)period_us;
    result.valid = 1U;
    return result;
}
