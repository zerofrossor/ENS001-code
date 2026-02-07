#include <stdio.h>
#include <string.h>  // 用于strncmp, sscanf
#include "uart_stdout.h"
#include "CMSDK_CM0.h"
#include "boost_select.h"

// 可调节参数（单位：微秒或寄存器值）
volatile uint32_t rest_time            = 0x64;   // 休止期：100us
volatile uint32_t silent_time          = 0x3E8;  // 静默时间：1000us
volatile uint32_t wave_freq            = 0x20;   // 波形发生器时钟频率（32MHz)
volatile uint32_t half_wave_period     = 0xC8;   // 正半波周期：200us
volatile uint32_t neg_half_wave_period = 0xC8;   // 负半波周期：200us
volatile uint32_t neg_offset           = 0;      // 负半波偏移量
volatile uint32_t DRV_ISEL_REG         = 0x00;   // 电流选择寄存器（0x00-0x07）

// 波形发生器块指针（指向WAVE_GEN_DRVA_BLK0）
CMSDK_WAVE_GEN_TypeDef *g_wave_gen_ptr = NULL;

// I2C1 接收测试用全局变量，保留以避免编译警告
volatile int i2c1_irq_occurred;
volatile int i2c1_err_irq_occurred;
volatile int read_data;
volatile int trigger = 0;
#define MAX_BUFFER_SIZE 100  // Define maximum buffer size
volatile uint8_t buffer[MAX_BUFFER_SIZE];  // Data buffer
volatile uint32_t index1 = 0;  // Current index in buffer

// 函数声明
int wavegen_driverA_pulse_test(CMSDK_WAVE_GEN_TypeDef *CMSDK_WAVEGEN_DRVA);
void parseCommand(const char *cmd);

/********************************************************************
 * wavegen_driverA_pulse_test (保持原样)
 ********************************************************************/
int wavegen_driverA_pulse_test(CMSDK_WAVE_GEN_TypeDef *CMSDK_WAVEGEN_DRVA) {
    int return_val = 0, err_code = 0;
    puts("\nDRIVER A PULSE TEST\n");
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_REST_T_REG           = rest_time;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_SILENT_T_REG         = silent_time;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_CLK_FREQ_REG         = wave_freq;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_HLF_WAVE_PRD_REG     = half_wave_period;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_HLF_WAVE_PRD_REG = neg_half_wave_period;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_CONFIG_REG           = 0x4D;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ISEL_REG             = DRV_ISEL_REG;
    for (int i = 0; i < 64; i++) {
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_ADDR_REG = i;
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_IN_WAVE_REG      = 0x2F;
    }
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ALT_LIM_REG        = 0;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_ALT_SILENT_LIM_REG = 0;
    if (CMSDK_WAVEGEN_DRVA == WAVE_GEN_DRVA_BLK0)
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_DELAY_LIM_REG = 0x640;
    else
        CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_DELAY_LIM_REG = 0xC80;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_SCALE_REG  = 1;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_NEG_OFFSET_REG = neg_offset;
    CMSDK_WAVEGEN_DRVA->WAVE_GEN_DRV_INT_REG        = 0;
    if (err_code) { puts("ERROR : Driver A Test Failed\n"); return_val = 1; }
    return return_val;
}

/********************************************************************
 * UART1 中断服务：接收串口指令，调用 parseCommand
 ********************************************************************/
void UART1_Handler(void) {
    uint8_t rev;
    static char command[100];
    static uint8_t cmd_index = 0;
    NVIC_ClearPendingIRQ(UART1_IRQn);
    if (((CMSDK_UART1->IIR & CMSDK_UART_IIR_INT_TYPE_Msk)>>CMSDK_UART_IIR_INT_TYPE_Pos)==0x2) {
        rev = CMSDK_UART1->RBR;
        if (rev!='\n' && rev!='\r') {
            if (cmd_index < sizeof(command)-1) command[cmd_index++] = rev;
        } else {
            command[cmd_index] = '\0';
            parseCommand(command);
            cmd_index = 0;
        }
    }
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;
}

/********************************************************************
 * parseCommand: 完整保留所有原指令处理，逐条打印 ACK
 ********************************************************************/
void parseCommand(const char *cmd) {
    uint32_t value;
    if (strncmp(cmd, "START_STIM",10)==0) {
        puts("Starting electrical stimulation...\n");
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 1;
        puts("[ACK] START_STIM executed.\n");
    } else if (strncmp(cmd, "STOP_STIM",9)==0) {
        puts("Stopping electrical stimulation...\n");
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 0;
        puts("[ACK] STOP_STIM executed.\n");
    } else if (strncmp(cmd, "SET_ISEL",8)==0) {
        sscanf(cmd+9,"%lu",&value);
        if (value<=7) {
            DRV_ISEL_REG = value;
            if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_ISEL_REG = value;
            printf("ISEL set to 0x%02X\n",value);
            puts("[ACK] SET_ISEL executed.\n");
        } else puts("[ERR] ISEL must be 0-7\n");
    } else if (strncmp(cmd,"SET_INWAVE",10)==0) {
        sscanf(cmd+11,"%lu",&value);
        if (value<=0xFF) {
            if (g_wave_gen_ptr) for (int i=0;i<64;i++){g_wave_gen_ptr->WAVE_GEN_DRV_IN_WAVE_ADDR_REG=i;g_wave_gen_ptr->WAVE_GEN_DRV_IN_WAVE_REG=value;}
            printf("IN_WAVE all points set to 0x%02X\n",value);
            puts("[ACK] SET_INWAVE executed.\n");
        } else puts("[ERR] IN_WAVE must be 0-255\n");
    } else if (strncmp(cmd,"SET_CURRENT_RANGE",17)==0) {
        sscanf(cmd+18,"%lu",&value);
        if (value>=1&&value<=8) {
            DRV_ISEL_REG=value-1;
            if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_ISEL_REG=DRV_ISEL_REG;
            printf("Current range set to 0x%02X\n",DRV_ISEL_REG);
            puts("[ACK] SET_CURRENT_RANGE executed.\n");
        } else puts("[ERR] CURRENT_RANGE must be 1-8\n");
    } else if (strncmp(cmd,"SET_REST_TIME",13)==0) {
        sscanf(cmd+14,"%lu",&value);
        rest_time=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_REST_T_REG=rest_time;
        printf("Rest time set to %lu\n",value);
        puts("[ACK] SET_REST_TIME executed.\n");
    } else if (strncmp(cmd,"SET_WAVE_FREQ",13)==0) {
        sscanf(cmd+14,"%lu",&value);
        wave_freq=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_CLK_FREQ_REG=wave_freq;
        printf("Wave frequency set to %lu\n",value);
        puts("[ACK] SET_WAVE_FREQ executed.\n");
    } else if (strncmp(cmd,"SET_SILENT_TIME",15)==0) {
        sscanf(cmd+16,"%lu",&value);
        silent_time=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_SILENT_T_REG=silent_time;
        printf("Silent time set to %lu\n",value);
        puts("[ACK] SET_SILENT_TIME executed.\n");
    } else if (strncmp(cmd,"SET_HALF_WAVE",13)==0) {
        sscanf(cmd+14,"%lu",&value);
        half_wave_period=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_HLF_WAVE_PRD_REG=half_wave_period;
        printf("Half wave period set to %lu\n",value);
        puts("[ACK] SET_HALF_WAVE executed.\n");
    } else if (strncmp(cmd,"SET_NEG_HALF_WAVE",17)==0) {
        sscanf(cmd+18,"%lu",&value);
        neg_half_wave_period=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_NEG_HLF_WAVE_PRD_REG=neg_half_wave_period;
        printf("Negative half wave period set to %lu\n",value);
        puts("[ACK] SET_NEG_HALF_WAVE executed.\n");
    } else if (strncmp(cmd,"SET_NEG_OFFSET",14)==0) {
        sscanf(cmd+15,"%lu",&value);
        neg_offset=value;
        if (g_wave_gen_ptr) g_wave_gen_ptr->WAVE_GEN_DRV_NEG_OFFSET_REG=neg_offset;
        printf("Negative offset set to %lu\n",value);
        puts("[ACK] SET_NEG_OFFSET executed.\n");
    } else {
        puts("[ERR] Unknown command.\n");
    }
}

/********************************************************************
 * I2C1 事件中断：修改为解析指令并调用 parseCommand
 ********************************************************************/
void I2C1_Event_Handler(void) {
    uint8_t rev;
    static char command[100];
    static uint8_t idx = 0;
    // 地址匹配清标志
    if (CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_ADDR_Msk) {
        (void)CMSDK_I2C1->I2C_STS;
        idx = 0;
    }
    // 接收数据
    if (CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_RXNE_Msk) {
        rev = CMSDK_I2C1->I2C_DR;
        if (idx < sizeof(command)-1) {
            command[idx++] = rev;
            // 遇到换行，解析命令
            if (rev == '\n') {
                command[idx] = '\0';
                parseCommand(command);
                puts("[ACK] Command via I2C processed.\n");
                idx = 0;
            }
        }
    }
    // STOP 条件：重启 I2C
    if (CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_STOPF_Msk) {
        CMSDK_I2C1->I2C_CR1 &= ~CMSDK_I2C_CR1_PE_Msk;
        CMSDK_I2C1->I2C_CR1 |= CMSDK_I2C_CR1_PE_Msk | CMSDK_I2C_CR1_ACK_Msk;
    }
}

/********************************************************************
 * I2C1 错误中断：保持原样
 ********************************************************************/
void I2C1_Error_Handler(void) {
    puts("waiting333!\r\n");
    if (CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk) {
        CMSDK_I2C1->I2C_STS_CLR = ~CMSDK_I2C_SR_ACK_FAIL_Msk;
    }
    i2c1_err_irq_occurred++;
}

/********************************************************************
 * main: 合并基石和 I2C 测试初始化
 ********************************************************************/
int main(void) {
    int result = 0;
    CMSDK_MTPREG->MTP_CR = 0x00000003;
    CMSDK_SYSCON->HSI_CTRL = (CMSDK_SYSCON->HSI_CTRL & ~CMSDK_SYSCON_HSI_FREQ_Msk)
                            | (0x3<<CMSDK_SYSCON_HSI_FREQ_Pos);
    CMSDK_SYSCON->APB_CLKEN = 0x1003 | 0x4000 | 0x0020;
    UartStdOutInit();
    boost_voltage_select_15V();
    CMSDK_GPIO->ALTFL |= (1<<24)|(1<<26);
    NVIC_EnableIRQ(UART1_IRQn);
    CMSDK_UART1->IER |= CMSDK_UART_IER_RDAI_EN_Msk;
    puts("ENS1 - WaveGen & I2C Test via UART and I2C\n");
    g_wave_gen_ptr = WAVE_GEN_DRVA_BLK0;
    result += wavegen_driverA_pulse_test(g_wave_gen_ptr);
    g_wave_gen_ptr->WAVE_GEN_DRV_CTRL_REG = 1;
    puts("Wave generator initialized. Awaiting commands...\n");
    // 禁用 I2C0
    CMSDK_GPIO->ALTFL &= ~((1<<12)|(1<<14));
    CMSDK_GPIO->PU    &= ~((1<<6)|(1<<7));
    // I2C1 初始化 P8/SDA, P9/SCL
    CMSDK_GPIO->ALTFL |= (2<<16)|(2<<18);
    CMSDK_GPIO->PU    |= (1<<8)|(1<<9);
    NVIC_DisableIRQ(I2C1_Event_IRQn); NVIC_ClearPendingIRQ(I2C1_Event_IRQn);
    NVIC_EnableIRQ(I2C1_Event_IRQn);
    NVIC_DisableIRQ(I2C1_Error_IRQn); NVIC_ClearPendingIRQ(I2C1_Error_IRQn);
    NVIC_EnableIRQ(I2C1_Error_IRQn);
    CMSDK_I2C1->I2C_CR2 = (1<<CMSDK_I2C_CR2_FREQDIV_Pos)
                        | CMSDK_I2C_CR2_BUF_INTEN_Msk
                        | CMSDK_I2C_CR2_EVT_INTEN_Msk
                        | CMSDK_I2C_CR2_ERR_INTEN_Msk;
    CMSDK_I2C1->I2C_CR1 = CMSDK_I2C_CR1_PE_Msk;
    CMSDK_I2C1->I2C_OAR = 0xA0;
    CMSDK_I2C1->I2C_CR1 |= CMSDK_I2C_CR1_ACK_Msk;
    puts("***I2C1 slave set as Receiver***");
    puts("**7-bit addressing mode**"); puts("**standard mode**");
    while (1) {}
    return 0;
}
