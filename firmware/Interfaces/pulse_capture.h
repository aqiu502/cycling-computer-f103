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
  uint64_t observed_ms;   // 中断处理时读取的单调时间，单位：毫秒。
} PulseCaptureRecord;

/**
 * @brief 初始化轮速脉冲采集硬件。
 */
void PulseCapture_Init(void);

/**
 * @brief 尝试读取一次车轮通道的捕获值。
 * @param capture_ticks 用来接收捕获值的变量地址。
 * @return 1 表示读到新值；0 表示没有新值或参数无效。
 */
uint8_t PulseCapture_TryReadWheel(uint16_t *capture_ticks);
#endif