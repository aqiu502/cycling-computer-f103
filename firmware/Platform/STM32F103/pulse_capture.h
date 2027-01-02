#ifndef PULSE_CAPTURE_H
#define PULSE_CAPTURE_H
#include <stdint.h>

// 脉冲采集的两个通道
typedef enum {
  PULSE_CHANNEL_WHEEL = 0, // 车轮信号，用于轮速和里程。
  PULSE_CHANNEL_CRANK = 1  // 曲柄信号，用于踏频。
} PulseChannel;

// 一次脉冲边沿的基本捕获记录
typedef struct {
  PulseChannel channel;   // 记录来自车轮还是曲柄通道。
  uint16_t capture_ticks; // 边沿发生时锁存的 TIM2 计数值。
  uint32_t observed_ms;   // 中断处理时读取的单调时间，单位：毫秒。
  uint32_t sequence;      // 捕获序号，在尝试入队前分配。
} PulseCaptureRecord;




/**
 * @brief 初始化轮速脉冲采集硬件。
 */
void PulseCapture_Init(void);



/**
 * @brief 启用 TIM2 通道 1 的捕获中断。
 * @note 调用前应先初始化脉冲采集和毫秒计时。
 */
void PulseCapture_EnableInterrupt(void);










/**
 * @brief 尝试从捕获队列取出一条记录。
 * @param record 用于接收记录的变量地址。
 * @return 1 表示取出成功；0 表示队列为空或接收地址无效。
 * @note 当前约定只有主循环调用此函数。
 */
uint8_t PulseCapture_Pop(PulseCaptureRecord *record);


#endif
