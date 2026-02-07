#include <stdio.h>
#include <string.h>  // 用于strncmp函数
#include "uart_stdout.h"
#include "CMSDK_CM0.h"
#include "boost_select.h"


// 可调节参数（单位：微秒或寄存器值）
volatile uint32_t rest_time            = 0x64;   // 休止期：100us
volatile uint32_t silent_time          = 0x3E8;  // 静默时间：1000us
volatile uint32_t wave_freq            = 0x20;   // 波形发生器时钟频率（32MHz）
volatile uint32_t half_wave_period     = 0xC8;   // 正半波周期：200us
volatile uint32_t neg_half_wave_period = 0xC8;   // 负半波周期：200us
volatile uint32_t neg_offset           = 0;      // 负半波偏移量
volatile uint32_t DRV_ISEL_REG         = 0x00;   // 电流选择寄存器（选择电流范围）


// 波形发生器块指针（指向WAVE_GEN_DRVA_BLK0）
CMSDK_WAVE_GEN_TypeDef *g_wave_gen_ptr = NULL;


/********************************************************************
 * wavegen_driverA_pulse_test
 * 用于测试波形生成器的脉冲模式配置。初始化波形发生器的各项参数，
 * 包括波形的时序设置、电流设置等。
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
		
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_CONFIG_REG = 0x0000004D;// 配置脉冲波模式
		
	  // 设定电流选择范围，范围从 0x00 到 0x07，0x06 代表特定电流强度
		
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ISEL_REG   = DRV_ISEL_REG;
		
   //设置电流：输出的电流大小由 ADDR_WG_DRV_ISEL_REG 和ADDR_WG_DRV_IN_wave_REG寄存器共同决定，输出电流大小 =（ADDR_WG_DRV_ISEL_REG+1） * （ADDR_WG_DRV_IN_wave_REG+1） * 33uA ，其中33uA 是最小单元电流。

    // 载入波形数据，最多支持 64 个数据点
    for (int i = 0; i < 64; i++) {
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_ADDR_REG = i;// 设置波形存储地址
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_REG = 0x2F;  // 设置波形数据（最大0xff）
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
 * UART1_Handler
 * UART中断服务函数，负责接收来自串口的数据，并根据指令动态更新参数。
 * 支持调整休止期、静默期、波形频率等参数。
 ********************************************************************/


void UART1_Handler(void)
{
    uint8_t rev_data;
    static char command[100];  // 命令缓存区
    static uint8_t cmd_index = 0;
    uint32_t value;

    NVIC_ClearPendingIRQ(UART1_IRQn);  // 清除UART中断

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
					
					
            // 解析命令并控制电刺激
            if (strncmp(command, "START_STIM", 10) == 0) {
                // 启动电刺激
                puts("Starting electrical stimulation...\n");
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 0x00000001;  // 启动电刺激
                }
            }
            else if (strncmp(command, "STOP_STIM", 9) == 0) {
                // 停止电刺激
                puts("Stopping electrical stimulation...\n");
                if (g_wave_gen_ptr != NULL) {
                    g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 0x00000000;  // 停止电刺激
                }
            }
						
						
            // 解析命令并更新电流选择范围
            if (strncmp(command, "SET_CURRENT_RANGE", 17) == 0) {
                // 提取电流选择范围的值，用户输入的是 1-8
                sscanf(command + 18, "%lu", &value);  // 获取命令后的数值

                // 限制电流选择范围为 1 到 8
                if (value >= 1 && value <= 8) {
                    // 将输入的 1-8 映射到 0x00-0x07
                    DRV_ISEL_REG = value - 1;  // 将 1 -> 0x00, 2 -> 0x01, ..., 8 -> 0x07

                    if (g_wave_gen_ptr != NULL) {
                        g_wave_gen_ptr->WAVE_GEN_DRV_ISEL_REG = DRV_ISEL_REG;  // 设置新的电流选择寄存器
                    }

                    printf("Current range updated to: 0x%02X\n", DRV_ISEL_REG);  // 输出新的电流选择值
                } else {
                    puts("Invalid value for current range. Valid range: 1 to 8\n");
                }
            }
            else {
                puts("Unknown command.\n");
            }
						
						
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
            // 重置命令缓存区索引
            cmd_index = 0;
        }
    }
    
    // 重新使能UART中断
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;
}


/********************************************************************
 * main
 * 初始化系统时钟、外设、UART和波形发生器，
 * 调用波形生成测试函数后进入主循环等待UART命令。
 ********************************************************************/


int main(void)
{
    int result = 0;

    // 1. 系统时钟初始化
    CMSDK_MTPREG->MTP_CR = 0x00000003;  // 初始化MTP寄存器
    // 设置HSI频率为32MHz
    CMSDK_SYSCON->HSI_CTRL = (CMSDK_SYSCON->HSI_CTRL & ~CMSDK_SYSCON_HSI_FREQ_Msk) | (0x3 << CMSDK_SYSCON_HSI_FREQ_Pos);
    // 使能UART、GPIO以及波形发生器所需外设时钟
    CMSDK_SYSCON->APB_CLKEN = 0x1003 | 0x4000;

    // 2. 初始化UART标准输出
    UartStdOutInit();

    // 3. 选择BOOST电压（例如选择15V）
    boost_voltage_select_15V();

    // 4. 配置UART1所需GPIO（设置TX/RX ALT功能）
    CMSDK_GPIO->ALTFL |= (1 << 24) | (1 << 26);

    // 5. 配置并使能UART1中断
    NVIC_DisableIRQ(UART1_IRQn);
    NVIC_ClearPendingIRQ(UART1_IRQn);
    NVIC_EnableIRQ(UART1_IRQn);
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;

    puts("ENS1 - Wave Generator Parameter Adjustment via UART\n");

    // 6. 设置波形生成器模块
    g_wave_gen_ptr = WAVE_GEN_DRVA_BLK0;  // 指定波形生成器模块（例如：WAVE_GEN_DRVA_BLK0）

    // 7. 调用波形生成测试函数进行初始化
    result += wavegen_driverA_pulse_test(g_wave_gen_ptr);
    
    // 使能波形生成块（仅Bit0有效）
    g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 0x01;

    puts("Wave generator initialized. Awaiting UART commands...\n");

    // 8. 主循环：等待UART命令进行动态参数调节
    while (1) {
        // 可以添加其他任务或者低功耗等待
    }

    return 0;
}
