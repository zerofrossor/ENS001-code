#include <stdio.h>
#include <string.h>
#include "uart_stdout.h"
#include "CMSDK_CM0.h"
#include "boost_select.h"

// ??????(???)
// ?????????????????
volatile uint32_t rest_time            = 0x64;   // ????:100us
volatile uint32_t silent_time          = 0x3E8;  // ????:1000us
volatile uint32_t wave_freq            = 0x20;   // ???????(????32MHz)
volatile uint32_t half_wave_period     = 0xC8;   // ????:200us
volatile uint32_t neg_half_wave_period = 0xC8;   // ????:200us
volatile uint32_t neg_offset           = 0;      // ????
volatile uint32_t DRV_ISEL_REG           = 0x06;      // ????


// ????:?????????????(???WAVE_GEN_DRVA_BLK0??)
CMSDK_WAVE_GEN_TypeDef *g_wave_gen_ptr = NULL;


/********************************************************************
 * ???????A PULSE????
 * ??????????????,??????????????
 ********************************************************************/
int wavegen_driverA_pulse_test(CMSDK_WAVE_GEN_TypeDef *CMSDK_WAVEGEN_DRVA)
{

	  int return_val = 0;   // 初始化返回值
    int err_code = 0;     // 初始化错误代码

    puts("\nDRIVER A PULSE TEST\n");

		// 设置脉冲波形的"休止期"，单位为100us
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_REST_T_REG            = rest_time;            // 100us 休止期
	
    // 设置静默时间，单位为1000us
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_SILENT_T_REG          = silent_time;          // 1000us 静默期
	
	  // 设置波形发生器的时钟频率，32MHz
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_CLK_FREQ_REG       	 = wave_freq;            // 32MHz PCLK
	
	  // 设置正半波周期，单位为200us
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_HLF_WAVE_PRD_REG      = half_wave_period;     // 正半波周期
	
	  // 设置负半波周期，单位为200us
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_HLF_WAVE_PRD_REG  = neg_half_wave_period; // 负半波周期

    // 配置波形驱动器，启用以下模式：
    // bit 0: 休止期启用
    // bit 1: 负半波启用
    // bit 2: 静默期启用
    // bit 3: B源启用（如果需要双电极）
    // bit 5: 连续模式（不间断输出）
    // bit 6: 多电极模式（如果多个电极需要同步）
		
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_CONFIG_REG = 0x0000004F;// 配置脉冲波模式
		
	  // 设定电流选择范围，范围从 0x00 到 0x07，0x06 代表特定电流强度
		
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ISEL_REG   = DRV_ISEL_REG;
		
   //设置电流：输出的电流大小由 ADDR_WG_DRV_ISEL_REG 和ADDR_WG_DRV_IN_wave_REG寄存器共同决定，输出电流大小 =（ADDR_WG_DRV_ISEL_REG+1） * （ADDR_WG_DRV_IN_wave_REG+1） * 33uA ，其中33uA 是最小单元电流。

    // 载入波形数据，最多支持 64 个数据点
    for (int i = 0; i < 64; i++) {
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_ADDR_REG = i;// 设置波形存储地址
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_REG = 0xFF;  // 设置波形数据（最大0xff）
    }

    // 设置交替模式的限制（如果不使用交替模式，这里设置为 0）
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ALT_LIM_REG         = 0x00000000;// 不使用交替波形模式
		
    // 交替模式静默时间（如果不使用交替模式，这里设置为 0）
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ALT_SILENT_LIM_REG  = 0x00000000;

    
		// 设置延迟时间：
    // - 如果当前驱动器是 `WAVE_GEN_DRVA_BLK0`，延迟 1600 个时钟周期
    // - 如果是 `WAVE_GEN_DRVA_BLK1`，延迟 3200 个时钟周期
    if (CMSDK_WAVEGEN_DRVA == WAVE_GEN_DRVA_BLK0) {
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_DELAY_LIM_REG = 0x00000640; // 1600
    } else if (CMSDK_WAVEGEN_DRVA == WAVE_GEN_DRVA_BLK1) {
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_DELAY_LIM_REG = 0x00000C80; // 3200
    }

    // 负半波缩放因子（调整负半波幅值，如果超过255，则从0开始增加）
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_SCALE_REG  = 1;
		// 负半波偏移（调整负半波的基准值）
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_OFFSET_REG = neg_offset;
		
		
    // 清除中断寄存器，确保不会触发错误中断
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_INT_REG = 0x0;
		
		
    /* 生成返回值 */
    if (err_code != 0) {
        puts("\nERROR : Driver A Test Failed\n");
        return_val = 1;
        err_code = 0;
    }

    return return_val;
}


/********************************************************************
 * UART1 ??????:?????????????
 * ??????????????????????
 ********************************************************************/
void UART1_Handler(void)
{
    uint8_t rev_data;
    static char command[100];  // ????????
    static uint8_t cmd_index = 0;
    uint32_t value;

    NVIC_ClearPendingIRQ(UART1_IRQn); // ???????

    // ???????????(??INT???0x2)
    if (((CMSDK_UART1->IIR & CMSDK_UART_IIR_INT_TYPE_Msk) >> CMSDK_UART_IIR_INT_TYPE_Pos) == 0x2)
    {
        // ????????
        rev_data = CMSDK_UART1->RBR;

        // ???????,???????
        if (rev_data != '\n' && rev_data != '\r') {
            if (cmd_index < sizeof(command) - 1) {
                command[cmd_index++] = rev_data;
            }
        } else {
            // ??????,????,????????
            command[cmd_index] = '\0';

            // ??????????
            if (strncmp(command, "SET_REST_TIME", 13) == 0) {
                sscanf(command + 14, "%lu", &value);
                rest_time = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_REST_T_REG = rest_time;
                }
                puts("Rest time updated.\n");
            }
            else if (strncmp(command, "SET_WAVE_FREQ", 13) == 0) {
                sscanf(command + 14, "%lu", &value);
                wave_freq = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_CLK_FREQ_REG = wave_freq;
                }
                puts("Wave frequency updated.\n");
            }
            else if (strncmp(command, "SET_SILENT_TIME", 15) == 0) {
                sscanf(command + 16, "%lu", &value);
                silent_time = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_SILENT_T_REG = silent_time;
                }
                puts("Silent time updated.\n");
            }
            else if (strncmp(command, "SET_HALF_WAVE", 13) == 0) {
                sscanf(command + 14, "%lu", &value);
                half_wave_period = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_HLF_WAVE_PRD_REG = half_wave_period;
                }
                puts("Half wave period updated.\n");
            }
            else if (strncmp(command, "SET_NEG_HALF_WAVE", 17) == 0) {
                sscanf(command + 18, "%lu", &value);
                neg_half_wave_period = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_NEG_HLF_WAVE_PRD_REG = neg_half_wave_period;
                }
                puts("Negative half wave period updated.\n");
            }
            else if (strncmp(command, "SET_NEG_OFFSET", 14) == 0) {
                sscanf(command + 15, "%lu", &value);
                neg_offset = value;
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_NEG_OFFSET_REG = neg_offset;
                }
                puts("Negative offset updated.\n");
            }
            else {
                puts("Unknown command.\n");
            }
            // ??????,?????????
            cmd_index = 0;
        }
    }
    // ??????????
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;
}


/********************************************************************
 * ???:???????????UART??????,
 * ???????????,??????????UART??
 ********************************************************************/
int main(void)
{
    int result = 0;

    // 1. ??????
	   //设置为最大时钟周期，以便它也可以运行  以进行定时模拟
    CMSDK_MTPREG->MTP_CR = 0x00000003;
    // set hsi frequency as 32MHz
    CMSDK_SYSCON->HSI_CTRL = (CMSDK_SYSCON->HSI_CTRL & ~CMSDK_SYSCON_HSI_FREQ_Msk) | (0x3 << CMSDK_SYSCON_HSI_FREQ_Pos);
    // 使能 uart & WAVE_GEN pclk
    // ??UART?GPIO????????????(???????????)
    CMSDK_SYSCON->APB_CLKEN = 0x1003 | 0x4000;

    // 2. ???UART(????)  
    UartStdOutInit();

    // 3. ??BOOST??(????45V)
    boost_voltage_select_15V();

    // 4. ??UART1??GPIO(??ALT??)
    CMSDK_GPIO->ALTFL |= (1 << 24) | (1 << 26);

    // 5. ?????UART1??
    NVIC_DisableIRQ(UART1_IRQn);
    NVIC_ClearPendingIRQ(UART1_IRQn);
    NVIC_EnableIRQ(UART1_IRQn);
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;

    // ??????
    puts("ENS1 - Wave Generator Parameter Adjustment via UART\n");

    // 6. ??????????:??????????????A?(????WAVE_GEN_DRVA_BLK0)
    g_wave_gen_ptr = WAVE_GEN_DRVA_BLK0;  // ??????????????

    // 7. ????????????????
    result += wavegen_driverA_pulse_test(g_wave_gen_ptr);
    
    // ????(????????)
    g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 0x00000001;

    puts("Wave generator initialized. Awaiting UART commands...\n");

    // 8. ???:????UART??????????
    while (1) {
        // ??????????????????
    }

    return 0;
}
