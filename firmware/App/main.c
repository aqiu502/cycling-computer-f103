#include "pulse_capture.h"
#include "timebase.h"
#include "wheel_meter.h"

int main(void) {
  // 配置 PA0 和 TIM2，准备采集轮速信号。
  PulseCapture_Init();

  // 配置 SysTick 每 1 毫秒触发一次中断。
  Timebase_Init();

  while (1) {
    uint16_t captured_ticks;

    // 已经收到过有效信号时，检查距离上次信号是否达到停车阈值。
    WheelMeter_CheckTimeout(&system_millis);

    // 有新捕获值时，保存数值并增加读取次数。
    if (PulseCapture_TryReadWheel(&captured_ticks) == 1U) {
      WheelMeter_OnCapture(captured_ticks, &system_millis);
    }
  }
}
