#include <stdint.h>
#include "stm32f10x.h"  // 提供 Cortex-M3 寄存器和 CMSIS 操作函数

/* 应用程序占用的 Flash 地址范围，结束地址不包含在范围内 */
#define APP_FLASH_START_ADDR  (0x08004000UL)
#define APP_FLASH_END_ADDR    (0x08010000UL)

/* STM32F103C8T6 的 SRAM 地址范围，栈顶可等于结束地址 */
#define MCU_SRAM_START_ADDR   (0x20000000UL)
#define MCU_SRAM_END_ADDR     (0x20005000UL)

/* STM32F103C8T6 有 43 个外部中断，NVIC 用两个 32 位寄存器组管理它们 */
#define NVIC_REGISTER_BANK_COUNT (2U)

/* 应用复位入口的函数类型：不接收参数，也不会正常返回 */
typedef void (*app_entry_t)(void);

/*
 * 切换到应用自己的主栈并直接跳到复位入口。
 * naked 表示编译器不生成普通函数的入栈/出栈代码；切换 MSP 后只能执行汇编跳转。
 */
__attribute__((naked, noreturn))
static void Boot_EnterApp(uint32_t app_initial_msp, app_entry_t app_entry)
{
    __asm volatile (
        "msr msp, r0\n"  /* 把应用向量表给出的栈顶地址写入主栈指针 */
        "bx r1\n"        /* 通过应用复位入口跳转，并由地址最低位保持 Thumb 状态 */
    );
}

int main(void)
{
    const volatile uint32_t *app_vectors =
            (const volatile uint32_t *)APP_FLASH_START_ADDR; // 指向应用向量表
    uint32_t app_initial_msp = app_vectors[0];            // 读取主栈初值
    uint32_t app_reset_vector = app_vectors[1];           // 读取复位入口 
    
    /* 栈向低地址生长，所以栈顶必须严格高于 SRAM 起点、且不超过 SRAM 末地址 */
    if ((app_initial_msp <= MCU_SRAM_START_ADDR) ||
        (app_initial_msp > MCU_SRAM_END_ADDR) ||    // 栈顶可以等于 SRAM 末地址
        ((app_initial_msp & 0x7U) != 0U))           // Cortex-M3 初始栈顶按 8 字节对齐
    {
        while (1)  // 栈地址非法时停在这里
        {
            /* 暂时保持停留，后续再加入错误提示 */
        }
    }

    /* 清除最低位的 Thumb 状态标志，得到实际复位入口地址 */
    uint32_t app_reset_address = app_reset_vector & ~1UL;

    /* 入口最低位必须为 1，表示处理器以 Thumb 状态执行 */
    if ((app_reset_vector & 1U) == 0U ||
        app_reset_address < APP_FLASH_START_ADDR ||  // 入口不能在应用区之前
        app_reset_address >= APP_FLASH_END_ADDR)     // 应用区结束地址不包含在内
    {
        while (1)  // 入口不合法时安全停住
        {
            /* 等待修复应用固件 */
        }
    }

    /* 保存带 Thumb 标志的复位入口，后续跳转必须保留最低位 */
    app_entry_t app_entry = (app_entry_t)app_reset_vector;

    /* 屏蔽 CPU 全局中断，避免切换向量表和主栈时进入旧中断 */
    __disable_irq();

    /* 停止 Bootloader 的系统节拍，并清掉已挂起的节拍与 PendSV 事件 */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL = 0U;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;

    /* 关闭并清除 STM32F103C8T6 实现的两个外部中断寄存器组 */
    for (uint32_t bank = 0U; bank < NVIC_REGISTER_BANK_COUNT; bank++)
    {
        NVIC->ICER[bank] = 0xFFFFFFFFUL; /* 禁止该组所有外部中断 */
        NVIC->ICPR[bank] = 0xFFFFFFFFUL; /* 清除该组遗留的挂起标志 */
    }

    /* 设置应用向量表；App 的 SystemInit 也按 VECT_TAB_OFFSET=0x4000 配置它 */
    SCB->VTOR = APP_FLASH_START_ADDR;

    /* 确保向量表写入完成，后续取指使用新的向量表配置 */
    __DSB();
    __ISB();

    /* 确保应用以特权线程模式使用 MSP，而不是沿用其他栈模式 */
    __set_CONTROL(0U);
    __ISB();

    /* 汇编入口会先切换 MSP，再跳进 App；这里之后不能再使用 Bootloader 的栈 */
    Boot_EnterApp(app_initial_msp, app_entry);

    /* Boot_EnterApp 声明为 noreturn，正常情况下不会执行到这里 */
    while (1)
    {
    }


}
