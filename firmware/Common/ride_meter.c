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
    RideSpeedResult result = {0U, 0U}; // 默认无效，异常输入直接返回。
    if ((circumference_mm == 0U) || (period_us == 0U))
    {
        return result; // 周长不能为零，周期也不能作为零除数。
    }

    // 毫米转厘米除以 10，微秒转秒乘以 1000000。
    // 先转为 64 位，避免乘法在 32 位范围内提前溢出。
    uint64_t speed = ((uint64_t)circumference_mm * 100000U) / period_us;
    if (speed > UINT32_MAX)
    {
        return result; // 输出字段放不下时，避免截断成错误速度。
    }
    result.speed_cm_s = (uint32_t)speed;
    result.valid = 1U;
    return result;
}
