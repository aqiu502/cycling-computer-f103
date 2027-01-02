#include "pulse_capture.h"
#include "stm32f10x.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_tim.h"
#include "timebase.h" // 提供 system_millis 的声明。

#include "misc.h" // 提供标准外设库的 NVIC 配置接口。



// 捕获队列的格子数量；留一个空格区分队列空和满。
#define CAPTURE_QUEUE_SIZE (8U)

// 队列中每个格子保存一条脉冲捕获记录。
static PulseCaptureRecord capture_queue[CAPTURE_QUEUE_SIZE];

// 中断使用写入位置，主循环使用读取位置。
static volatile uint8_t capture_write_index = 0U;
static volatile uint8_t capture_read_index = 0U;

// 因队列已满而无法入队的捕获记录次数。
static volatile uint32_t capture_queue_drop_count = 0U;

// 车轮通道的原始捕获序号，只由 TIM2 捕获中断更新。
static uint32_t wheel_capture_sequence = 0U;
// 曲柄通道的原始捕获序号，只由 TIM2 捕获中断更新。
static uint32_t crank_capture_sequence = 0U;



/**
 * @brief 计算环形队列中的下一个位置。
 * @param index 当前的位置，范围为 0 到 CAPTURE_QUEUE_SIZE - 1。
 * @return 下一个位置，到达末尾后回到 0。
 */
static uint8_t PulseCapture_NextIndex(uint8_t index)
{
  // 加 1 后取余，让最后一个位置的下一个位置回到 0。
  return (uint8_t)((index + 1U) % CAPTURE_QUEUE_SIZE);
}




/**
 * @brief 尝试将一条捕获记录放入队列。
 * @param record 指向要保存的有效捕获记录。
 * @return 1 表示入队成功；0 表示队列已满。
 * @note 当前约定只有捕获中断调用此函数，record 不能为 NULL。
 */
static uint8_t PulseCapture_Push(const PulseCaptureRecord *record)
{
  // 计算本次写入后，写入位置应该前进到哪里。
  uint8_t next_index = PulseCapture_NextIndex(capture_write_index);

  // 下一格碰到读取位置，说明队列已满，不能覆盖未读取的数据。
  if (next_index == capture_read_index)
  {

    // 本次记录没有入队，记下一次丢失。
    capture_queue_drop_count++;

    return 0U;
  }

  // 先将整条记录复制到当前写入位置。
  capture_queue[capture_write_index] = *record;

  // 保证记录写入先于写入位置的发布；同时约束编译器和处理器的访问顺序。
  __asm volatile("dmb" ::: "memory");

  // 发布新的写入位置，让主循环知道有一条新记录。
  capture_write_index = next_index;

  return 1U;
}




/**
 * @brief 尝试从捕获队列取出一条记录。
 * @param record 用于接收记录的变量地址。
 * @return 1 表示取出成功；0 表示队列为空或接收地址无效。
 * @note 当前约定只有主循环调用此函数。
 */
uint8_t PulseCapture_Pop(PulseCaptureRecord *record)
{
  // 没有接收地址时，不能向调用者写入记录。
  if (record == 0)
  {
    return 0U;
  }

  // 读写位置相同，表示当前队列为空。
  if (capture_read_index == capture_write_index)
  {
    return 0U;
  }

  // 先确认写入位置，再读取对应位置的完整记录。
  __asm volatile("dmb" ::: "memory");

  // 将队列中的记录复制给调用者。
  *record = capture_queue[capture_read_index];

  // 确保记录复制完成，再允许中断复用这个格子。
  __asm volatile("dmb" ::: "memory");

  // 移动读取位置，表示这一格已经取走。
  capture_read_index = PulseCapture_NextIndex(capture_read_index);

  return 1U;
}





/**
 * @brief 处理 TIM2 轮速和踏频通道的捕获中断。
 * @note 将已启用通道的捕获记录放入队列，供主循环读取。
 */
void TIM2_IRQHandler(void)
{

  // 判断是否为已启用的 TIM2 通道 1 捕获中断。
  if (TIM_GetITStatus(TIM2, TIM_IT_CC1) != RESET)
  {
    PulseCaptureRecord record;

    // 标记信号来自车轮通道。
    record.channel = PULSE_CHANNEL_WHEEL;

    // 读取硬件在边沿到来时锁存的计数值。
    record.capture_ticks = TIM_GetCapture1(TIM2);

    // 记录中断处理时的毫秒计数。
    record.observed_ms = system_millis;

    // 每次读取到车轮捕获都先分配序号，入队失败也不回退。
    wheel_capture_sequence++;
    record.sequence = wheel_capture_sequence;

    // 尝试入队；队列满时，Push 内部会增加丢失计数。
    (void)PulseCapture_Push(&record);
  }



  // 判断是否为已启用的 TIM2 通道 2 捕获中断。
  if (TIM_GetITStatus(TIM2, TIM_IT_CC2) != RESET)
  {
    PulseCaptureRecord record;

    // 标记信号来自曲柄通道。
    record.channel = PULSE_CHANNEL_CRANK;

    // 读取通道 2 在边沿到来时锁存的计数值。
    record.capture_ticks = TIM_GetCapture2(TIM2);

    // 记录中断处理时的毫秒计数。
    record.observed_ms = system_millis;

    // 每次读取到曲柄捕获都先分配序号，入队失败也不回退。
    crank_capture_sequence++;
    record.sequence = crank_capture_sequence;

    // 尝试入队；队列满时由 Push 增加丢失计数。
    (void)PulseCapture_Push(&record);
  }
}



/**
 * @brief 初始化脉冲采集所需要的硬件：引脚、定时器2
 *
 */
void PulseCapture_Init(void)
{
  // 开启GPIOA的外设时钟
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

  GPIO_InitTypeDef gpio_init;

  // 先为结构体填入标准库提供的默认值。
  GPIO_StructInit(&gpio_init);

  // PA0 用于轮速，PA1 预留给踏频；两者都使用内部上拉输入。
  gpio_init.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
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
  // 复用相同的捕获设置,只修改一下通道，然后将两个通道都配置好。
  capture.TIM_Channel = TIM_Channel_2;
  TIM_ICInit(TIM2, &capture);

  // 启动 TIM2，让计数器开始运行。
  TIM_Cmd(TIM2, ENABLE);

  //==== PA0 和 TIM2 通道 1 的联系，是 STM32 芯片内部预先设计好的。
  //==== 在默认引脚映射下，PA0 的输入信号可以送到 TIM2 的通道 1。
}



/**
 * @brief 启用 TIM2 通道 1 的捕获中断。
 * @note 调用前应先初始化脉冲采集和毫秒计时。
 */
void PulseCapture_EnableInterrupt(void)
{
  NVIC_InitTypeDef nvic_init;

  // 启用前清除旧的通道 1 捕获标志和捕获覆盖标志。
  TIM_ClearITPendingBit(TIM2, TIM_IT_CC1);
  TIM_ClearFlag(TIM2, TIM_FLAG_CC1OF);
  // 启用前清除通道 2 旧的捕获标志和捕获覆盖标志。
  TIM_ClearITPendingBit(TIM2, TIM_IT_CC2);
  TIM_ClearFlag(TIM2, TIM_FLAG_CC2OF);

  // 清除 NVIC 中可能遗留的 TIM2 待处理中断。
  NVIC_ClearPendingIRQ(TIM2_IRQn);

  // 将优先级位用于抢占优先级；当前工程尚未配置其他外部中断。
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

  // 配置并启用 TIM2 的 NVIC 中断入口。
  nvic_init.NVIC_IRQChannel = TIM2_IRQn;
  nvic_init.NVIC_IRQChannelPreemptionPriority = 4U;
  nvic_init.NVIC_IRQChannelSubPriority = 0U;
  nvic_init.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&nvic_init);

  // 最后允许 TIM2 通道 1 产生捕获中断请求。
  TIM_ITConfig(TIM2, TIM_IT_CC1, ENABLE);
  // 允许 TIM2 通道 2 产生捕获中断请求。
  TIM_ITConfig(TIM2, TIM_IT_CC2, ENABLE);
}
