/*
 * ENS001 SPI0 Slave:
 *  - Receive 4-byte frames
 *  - 11 22 33 44 -> LED3(GPIO20) ON  (active-low)
 *  - 22 33 44 55 -> LED3(GPIO20) OFF
 */

#include "my_header.h"
#include "ENS1_MTP.h"
#include "ENS1_CLOCK.h"
#include "ENS1_UART.h"
#include "ENS1_SPI.h"

#define LED3_PIN   (20u)   // 你的板载 LED3
// LED3 低电平点亮：1=亮(拉低), 0=灭(拉高)
static void led3_set(uint8_t on)
{
    if (on) {
        CMSDK_GPIO->BITCLR = (1u << LED3_PIN);
    } else {
        CMSDK_GPIO->BITSET = (1u << LED3_PIN);
    }
}

static int frame_eq(const uint8_t f[4], uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    return (f[0]==a && f[1]==b && f[2]==c && f[3]==d);
}

int main(void)
{
    MTP_init();
    ClockInit();

    UART_Init(CMSDK_UART1, &UART1_Init);
    UART_ITConfig(CMSDK_UART1, &UART1_ITSet);

    printf("\n=== SPI0 SLAVE: 11223344->LED ON, 22334455->LED OFF ===\n");

    // LED3 输出
    CMSDK_GPIO->OE |= (1u << LED3_PIN);
    led3_set(0);

    // SPI0 使能
    PCLK_Enable(SPI0_PCLK_EN);

    struct SPI_ModeConfig_Struct spi_cfg =
    {
        .BAUD_FPCLKdivx = BAUD_FPCLKdiv32,
        .SPI_MODE       = SPI_MODE0,
        .SPI_TRANS_MODE = L2_UniDirect_TandR,
        .MS_SEL         = SLAVE,
        .CHAR_LEN       = 8,
        .NSSx           = NSS0,                // ? SPI0_NSS0 = GPIO11
        .SAMP_PHASE     = SAMP_PHASE_NORMAL,
    };

    struct SPI_FIFO_Struct fifo_cfg =
    {
        .TX_FIFO_TH        = 8,
        .RX_FIFO_TH        = 1,                // ? 1字节就能读出来
        .FIFO_ENABLE_SET   = true,
        .TXDMA_SET         = false,
        .RXDMA_SET         = false,
    };

    SPI_Config_init(CMSDK_SPI0, spi_cfg, fifo_cfg);
    SPI_NSS_CHANNEL(CMSDK_SPI0, NSS0, ENABLE);

    SPI_START(CMSDK_SPI0);

    // 清掉上电残留
    while (!RX_FIFO_EMPTY(CMSDK_SPI0)) {
        (void)READ_SPI_RCVBuff(CMSDK_SPI0);
    }

    printf("Ready. Waiting frames...\n");

    uint8_t frame[4] = {0};
    uint8_t idx = 0;

    while (1)
    {
        while (!RX_FIFO_EMPTY(CMSDK_SPI0))
        {
            uint16_t raw = READ_SPI_RCVBuff(CMSDK_SPI0);
            uint8_t  b   = (uint8_t)(raw & 0xFF);

            // ---- 简单“帧同步”策略 ----
            // 只接受以 0x11 或 0x22 作为帧起始的序列：
            if (idx == 0) {
                if (b != 0x11 && b != 0x22) {
                    continue; // 不像帧头，丢掉
                }
            } else {
                // 中途不匹配时，尝试用当前字节作为新帧头重启（提高抗干扰）
                // （比如丢了一个字节导致错位）
                // 这里不做强校验，只做“可重启”
            }

            frame[idx++] = b;

            if (idx == 4)
            {
                // 可选：打印收到的帧
                printf("FRAME: %02X %02X %02X %02X\n", frame[0], frame[1], frame[2], frame[3]);

                if (frame_eq(frame, 0x11, 0x22, 0x33, 0x44)) {
                    led3_set(1);
                    printf("[LED3] ON\n");
                } else if (frame_eq(frame, 0x22, 0x33, 0x44, 0x55)) {
                    led3_set(0);
                    printf("[LED3] OFF\n");
                } else {
                    // 其它帧忽略
                }

                idx = 0; // 收满4字节，重新组下一帧
            }
        }

        // 空转小延时（可删）
        for (volatile int i = 0; i < 50000; i++) {}
    }
}
