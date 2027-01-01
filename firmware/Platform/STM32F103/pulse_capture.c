#include "pulse_capture.h"
#include "stm32f10x.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_tim.h"

/**
 * @brief 初始化脉冲采集所需要的硬件：引脚、定时器2
 *
 */
void PulseCapture_Init(void) {
  // 开启GPIOA的外设时钟
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

  GPIO_InitTypeDef gpio_init;

  // 先为结构体填入标准库提供的默认值。
  GPIO_StructInit(&gpio_init);

  // 选择 PA0，并将它设置为内部上拉输入。
  gpio_init.GPIO_Pin = GPIO_Pin_0;
  gpio_init.GPIO_Mode = GPIO_Mode_IPU;
  gpio_init.GPIO_Speed = GPIO_Speed_50MHz;

  // 将上述配置应用到 GPIOA。
  GPIO_Init(GPIOA, &gpio_init);

  // 开启 TIM2 的外设时钟，供后续配置定时器使用。
  RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

  // 配置时间基础、配置捕获通道

  TIM_TimeBaseInitTypeDef time_base;
  TIM_ICInitTypeDef capture;

  // 恢复 TIM2 默认状态，清除此前可能留下的配置。
  TIM_DeInit(TIM2);

  // 先填入标准库默认值，再设置本项目需要的计数参数。
  TIM_TimeBaseStructInit(&time_base);
  time_base.TIM_Prescaler = 7199;
  time_base.TIM_Period = 65535;
  time_base.TIM_CounterMode = TIM_CounterMode_Up;
  time_base.TIM_ClockDivision = TIM_CKD_DIV1;
  TIM_TimeBaseInit(TIM2, &time_base);

  // 配置通道 1，捕获 PA0 输入信号的下降沿。
  TIM_ICStructInit(&capture);
  capture.TIM_Channel = TIM_Channel_1;
  capture.TIM_ICPolarity = TIM_ICPolarity_Falling;
  capture.TIM_ICSelection = TIM_ICSelection_DirectTI;
  capture.TIM_ICPrescaler = TIM_ICPSC_DIV1;
  capture.TIM_ICFilter = 0;
  TIM_ICInit(TIM2, &capture);

  // 启动 TIM2，让计数器开始运行。
  TIM_Cmd(TIM2, ENABLE);

  //==== PA0 和 TIM2 通道 1 的联系，是 STM32 芯片内部预先设计好的。
  //==== 在默认引脚映射下，PA0 的输入信号可以送到 TIM2 的通道 1。
}

/**
 * @brief 尝试读取 TIM2 通道 1 的新捕获值。
 * @param capture_ticks 用来接收捕获值的变量地址。
 * @return 1 表示读取成功；0 表示无新值或参数无效。
 */
uint8_t PulseCapture_TryReadWheel(uint16_t *capture_ticks) {
  // 没有接收地址时，不能向调用者写入数据。
  if (capture_ticks == 0) {
    return 0U;
  }

  // 捕获标志未置位，说明目前没有新值可读。
  if (TIM_GetFlagStatus(TIM2, TIM_FLAG_CC1) == RESET) {
    return 0U;
  }

  // 读取通道 1 锁存的计数值，交给调用者。
  *capture_ticks = TIM_GetCapture1(TIM2);
  return 1U;
}
