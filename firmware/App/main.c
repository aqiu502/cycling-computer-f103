#include "cadence_meter.h" // 提供踏频业务接口。
#include "pulse_capture.h"
#include "timebase.h"
#include "wheel_meter.h"





// 一路捕获记录的序号比较状态。
typedef struct
{
  uint32_t previous_sequence; // 上一次取出的该通道序号。
  uint8_t has_previous;       // 1 表示已有可用于比较的序号。
} CaptureSequenceState;

// 车轮和曲柄分别保存序号比较状态。
static CaptureSequenceState wheel_sequence_state = {0U, 0U};
static CaptureSequenceState crank_sequence_state = {0U, 0U};




/**
 * @brief 取出捕获队列中的记录并交给对应业务模块。
 * @note 记录时间为中断处理时读取的毫秒时间。
 */
static void App_ProcessCaptures(void)
{
  PulseCaptureRecord record;

  // 依次取出当前队列中的捕获记录。
  while (PulseCapture_Pop(&record) == 1U)
  {
    if (record.channel == PULSE_CHANNEL_WHEEL)
    {
      // 按记录时间检查轮速超时，再处理车轮捕获。
      WheelMeter_CheckTimeout(&record.observed_ms);
      WheelMeter_OnCapture(record.capture_ticks, &record.observed_ms);
    }
    else if (record.channel == PULSE_CHANNEL_CRANK)
    {
      // 曲柄捕获由踏频模块处理，不修改轮速状态。
      CadenceMeter_OnCapture(record.capture_ticks, record.observed_ms);
    }
  }
}





int main(void)
{
  // 配置 PA0 和 TIM2，准备采集轮速信号。
  PulseCapture_Init();

  // 配置 SysTick 每 1 毫秒触发一次中断。
  Timebase_Init();

  // 时间和捕获硬件准备好后，启用 TIM2 通道 1 捕获中断。
  PulseCapture_EnableInterrupt();


  while (1)
  {
    // 取出队列记录，分别交给轮速和踏频模块。
    App_ProcessCaptures();

    // 没有新信号时，继续检查车轮和曲柄是否超时。
    WheelMeter_CheckTimeout(&system_millis);
    CadenceMeter_CheckTimeout(system_millis);
  }
}
