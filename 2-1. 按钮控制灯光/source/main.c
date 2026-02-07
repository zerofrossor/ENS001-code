#include <stdio.h>
#include <stdint.h>
#include "uart_stdout.h"
#include "CMSDK_CM0.h"
#include "boost_select.h"

// ============================================================
// 目标：
//  - KEY4(GPIO5) 按一下：LED3(GPIO20) 亮
//  - 再按一下：LED3 灭
//
// 说明（来自你的开发板原理图）：
//  - KEY4 接在 GPIO5，按下通常为低电平（内部/外部上拉，按下拉到 GND）
//  - LED3 接在 GPIO20，并且是“低电平点亮”（GPIO20 拉低灌电流 -> LED 亮）
// ============================================================

// ---- 引脚定义 ----
#define KEY4_PIN        (5u)     // 按键 KEY4
#define LED3_PIN        (20u)    // LED3

// ---- 简易消抖参数 ----
// 没有用硬件定时器，采用“主循环计数”的方式做锁定消抖。
// 如果你 CPU 主频不一样，可以把这个数改大/改小。
#define DEBOUNCE_TICKS  (80000u)

// ---- 全局状态 ----
static volatile uint8_t  g_key4_event = 0;     // ISR 置位：捕获到一次有效按下事件
static volatile uint32_t g_debounce   = 0;     // 消抖计数：>0 时不允许再次触发
static volatile uint8_t  g_led3_on    = 0;     // LED3 状态：1=亮，0=灭

// ---------------------------------------------------------------
// UART1 exception handler (保持工程原样：只读数据，不做命令解析)
// ---------------------------------------------------------------
void UART1_Handler(void) {
    uint8_t rev_data = 0;
    NVIC_ClearPendingIRQ(UART1_IRQn); // Clear Pending NVIC interrupt

    // Line status
    if (((CMSDK_UART1->IIR & CMSDK_UART_IIR_INT_TYPE_Msk) >> CMSDK_UART_IIR_INT_TYPE_Pos) == 0x3) {
        CMSDK_UART1->IER &= ~CMSDK_UART_IER_RLSI_EN_Msk;
    }

    // Data Ready / Timeout
    if ((((CMSDK_UART1->IIR & CMSDK_UART_IIR_INT_TYPE_Msk) >> CMSDK_UART_IIR_INT_TYPE_Pos) == 0x2) ||
        (((CMSDK_UART1->IIR & CMSDK_UART_IIR_INT_TYPE_Msk) >> CMSDK_UART_IIR_INT_TYPE_Pos) == 0x6)) {
        CMSDK_UART1->IER &= ~CMSDK_UART_IER_RDAI_EN_Msk;
        rev_data = (uint8_t)CMSDK_UART1->RBR;
        (void)rev_data; // 防止未使用告警
        CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;
    }
}

// ---------------------------------------------------------------
// GPIO0_7 interrupt handler
//  - 只处理 GPIO5(KEY4)
//  - ISR 内只做“置标志 + 锁定消抖 + 屏蔽本路中断”
// ---------------------------------------------------------------
void GPIO0_7_Handler(void) { // EXTI_INT[0:7]
    // 清中断挂起（不清会反复进）
    CMSDK_EXTI->RISE_PEND_CLR = CMSDK_EXTI->RISE_PEND_STS;
    CMSDK_EXTI->FALL_PEND_CLR = CMSDK_EXTI->FALL_PEND_STS;

    // 只在：
    //  1) 当前按键为低电平（按下）
    //  2) 还没有处于消抖锁定
    //  时，认定为一次“有效按下”
    if ((g_debounce == 0u) && ((CMSDK_GPIO->DATAIN & (1u << KEY4_PIN)) == 0u)) {
        g_key4_event = 1u;
        g_debounce   = DEBOUNCE_TICKS;

        // 为了避免按住不放/抖动导致多次进入，先屏蔽这一位中断
        CMSDK_EXTI->IMR &= ~(1u << KEY4_PIN);
    }
}

// ---------------------------------------------------------------
// 简单 GPIO 初始化：按键输入上拉 + LED 输出
// ---------------------------------------------------------------
static void key4_led3_gpio_init(void) {
    // KEY4(GPIO5)：输入 + 上拉
    CMSDK_GPIO->PU |= (1u << KEY4_PIN);   // pull-up
    CMSDK_GPIO->IE |= (1u << KEY4_PIN);   // input enable

    // LED3(GPIO20)：输出
    CMSDK_GPIO->OE |= (1u << LED3_PIN);   // output enable

    // 默认灭：GPIO20 输出高（因为 LED3 是低电平点亮）
    CMSDK_GPIO->BITSET = (1u << LED3_PIN);
    g_led3_on = 0u;
}

// ---------------------------------------------------------------
// 设置 LED3 状态（1=亮，0=灭）
// ---------------------------------------------------------------
static void led3_set(uint8_t on) {
    if (on) {
        // 亮：拉低
        CMSDK_GPIO->BITCLR = (1u << LED3_PIN);
    } else {
        // 灭：拉高
        CMSDK_GPIO->BITSET = (1u << LED3_PIN);
    }
}

// ---------------------------------------------------------------
// main
// ---------------------------------------------------------------
int main(void) {
    // 1) 时钟/外设时钟
    CMSDK_MTPREG->MTP_CR = 0x00000003;
    CMSDK_SYSCON->HSI_CTRL = (CMSDK_SYSCON->HSI_CTRL & ~CMSDK_SYSCON_HSI_FREQ_Msk)
                           | (0x3 << CMSDK_SYSCON_HSI_FREQ_Pos); // 32MHz

    // 使能 UART/WAVE_GEN 等（保持原工程设置）
    CMSDK_SYSCON->APB_CLKEN = 0x1003 | 0x4000;

    // 2) Boost 电压选择（原工程默认 45V）
    boost_voltage_select_45V();

    // 3) UART 初始化 + UART1 引脚复用
    UartStdOutInit();
    CMSDK_GPIO->ALTFL |= (1u << 24) | (1u << 26);

    // UART1 中断开（保持原工程）
    NVIC_DisableIRQ(UART1_IRQn);
    NVIC_ClearPendingIRQ(UART1_IRQn);
    NVIC_EnableIRQ(UART1_IRQn);
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;

    // 4) 初始化按键与 LED
    key4_led3_gpio_init();

    // 5) 配置 KEY4(GPIO5) 的外部中断：下降沿触发
    NVIC_ClearPendingIRQ(GPIO0_7_IRQn);

    // 下降沿触发（按下从 1 -> 0）
    CMSDK_EXTI->FTSR |= (1u << KEY4_PIN);
    // 不用上升沿触发，确保禁用
    CMSDK_EXTI->RTSR &= ~(1u << KEY4_PIN);

    // 清一次 pending
    CMSDK_EXTI->RISE_PEND_CLR = CMSDK_EXTI->RISE_PEND_STS;
    CMSDK_EXTI->FALL_PEND_CLR = CMSDK_EXTI->FALL_PEND_STS;

    // 放开 EXTI mask
    CMSDK_EXTI->IMR |= (1u << KEY4_PIN);

    // 开 NVIC
    NVIC_EnableIRQ(GPIO0_7_IRQn);

    puts("KEY4(GPIO5) toggles LED3(GPIO20). Press once ON, press again OFF.\n");

    // 6) 主循环：处理按键事件 + 消抖释放
    while (1) {
        // 如果 ISR 捕获到一次有效按下事件
        if (g_key4_event) {
            g_key4_event = 0u;

            // 翻转 LED 状态
            g_led3_on ^= 1u;
            led3_set(g_led3_on);

            puts(g_led3_on ? "[LED3] ON\n" : "[LED3] OFF\n");
        }

        // 消抖计数递减
        if (g_debounce > 0u) {
            g_debounce--;
        }

        // 当消抖结束，并且按键已经松开（回到高电平），重新放开中断
        // 这样“长按不重复触发”，必须松手再按才会触发下一次
        if ((g_debounce == 0u) && ((CMSDK_GPIO->DATAIN & (1u << KEY4_PIN)) != 0u)) {
            CMSDK_EXTI->IMR |= (1u << KEY4_PIN);
        }
    }

    // never reach
    // UartEndSimulation();
    // return 0;
}
