#include <stdio.h>
#include "uart_stdout.h"
#include "CMSDK_driver.h"

int i2c_rx_test(CMSDK_I2C_TypeDef *CMSDK_I2C);
int wait_interrupt(CMSDK_I2C_TypeDef *CMSDK_I2C);

//global variables
volatile int i2c0_irq_occurred;
volatile int i2c0_err_irq_occurred;
volatile int i2c1_irq_occurred;
volatile int i2c1_err_irq_occurred;
volatile int read_data;

// --------------------------------------------------------------- //
//  I2C0 event exception handler                                   //
// --------------------------------------------------------------- //
void I2C0_Event_Handler(void) {
//rxne status interrupt
    if((CMSDK_I2C0->I2C_STS & CMSDK_I2C_SR_RXNE_Msk)==CMSDK_I2C_SR_RXNE_Msk) {	
    //Read Data Clear Interrupt
	read_data = CMSDK_I2C0->I2C_DR;//read from DR	
    }
//addr status interrupt
    if((CMSDK_I2C0->I2C_STS & CMSDK_I2C_SR_ADDR_Msk)==CMSDK_I2C_SR_ADDR_Msk) {
    //Read status Clear Interrupt
    }
//stopf status interrupt
    if((CMSDK_I2C0->I2C_STS & CMSDK_I2C_SR_STOPF_Msk)==CMSDK_I2C_SR_STOPF_Msk) {
    //disable i2c Clear Interrupt
	CMSDK_I2C0->I2C_CR1 &= ~CMSDK_I2C_CR1_PE_Msk;//clear pe
    }
    i2c0_irq_occurred++;
 
    return;

}
// --------------------------------------------------------------- //
//  I2C1 event exception handler                                   //
// --------------------------------------------------------------- //
void I2C1_Event_Handler(void) {
//rxne status interrupt
    if((CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_RXNE_Msk)==CMSDK_I2C_SR_RXNE_Msk) {	
    //Read Data Clear Interrupt
	read_data = CMSDK_I2C1->I2C_DR;//read from DR	
    }
//addr status interrupt
    if((CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_ADDR_Msk)==CMSDK_I2C_SR_ADDR_Msk) {
    //Read status Clear Interrupt
    }
//stopf status interrupt
    if((CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_STOPF_Msk)==CMSDK_I2C_SR_STOPF_Msk) {
    //disable i2c Clear Interrupt
	CMSDK_I2C1->I2C_CR1 &= ~CMSDK_I2C_CR1_PE_Msk;//clear pe
    }
    i2c1_irq_occurred++;
 
    return;

}
// --------------------------------------------------------------- //
//  I2C0 error exception handler                                   //
// --------------------------------------------------------------- //
void I2C0_Error_Handler(void) {
//af status interrupt
    if((CMSDK_I2C0->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk)==CMSDK_I2C_SR_ACK_FAIL_Msk) {
    //Clear Interrupt
    	CMSDK_I2C0->I2C_STS_CLR = ~CMSDK_I2C_SR_ACK_FAIL_Msk;//clear AF bit
    }
    i2c0_err_irq_occurred++;
 
    return;

}
// --------------------------------------------------------------- //
//  I2C1 error exception handler                                   //
// --------------------------------------------------------------- //
void I2C1_Error_Handler(void) {
//af status interrupt
    if((CMSDK_I2C1->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk)==CMSDK_I2C_SR_ACK_FAIL_Msk) {
    //Clear Interrupt
    	CMSDK_I2C1->I2C_STS_CLR = ~CMSDK_I2C_SR_ACK_FAIL_Msk;//clear AF bit
    }
    i2c1_err_irq_occurred++;
 
    return;

}
/*******main()*******/
int main()
{   
     int result=0;
     i2c0_irq_occurred = 0;
     i2c0_err_irq_occurred = 0;
     i2c1_irq_occurred = 0;
     i2c1_err_irq_occurred = 0;

    // enable uart & i2c pclk
    CMSDK_SYSCON->APB_CLKEN = 0x0033;
   
    //By default test Run for 8MHZ(and mtp_wait=0), if need to run for different frequencies(16MHZ/23MHZ/4MHZ),pass switches(as FREQ=16 MTP_WAIT=1) from command line and run through bootloder. 
 
    // UART init
    UartStdOutInit();

    // Test banner message and revision number
    puts("ENS1 - i2c_slave_rx_test - $Revision: R001\n");   

    NVIC_DisableIRQ(I2C0_Event_IRQn);//Disable NVIC interrupt for I2C event
    NVIC_ClearPendingIRQ(I2C0_Event_IRQn);//Clear Pending NVIC interrupt for I2C event
    NVIC_DisableIRQ(I2C0_Error_IRQn);//Disable NVIC interrupt for I2C error
    NVIC_ClearPendingIRQ(I2C0_Error_IRQn);//Clear Pending NVIC interrupt for I2C error

    NVIC_DisableIRQ(I2C1_Event_IRQn);//Disable NVIC interrupt for I2C event
    NVIC_ClearPendingIRQ(I2C1_Event_IRQn);//Clear Pending NVIC interrupt for I2C event
    NVIC_DisableIRQ(I2C1_Error_IRQn);//Disable NVIC interrupt for I2C error
    NVIC_ClearPendingIRQ(I2C1_Error_IRQn);//Clear Pending NVIC interrupt for I2C error

    //config gpio lower ALT FUNC select for I2C0 & I2C1
    CMSDK_GPIO->ALTFL |= (1 << 12) | (1 << 14) | (2 << 16) | (2 << 18);
    //set I2C sda & scl pull up
    CMSDK_GPIO->PU |= (1<<6) | (1<<7) | (1<<8) | (1<<9);

    //I2C0 test
    result += i2c_rx_test(CMSDK_I2C0);
    //I2C1 test
    result += i2c_rx_test(CMSDK_I2C1);

    if (result==0) {
    puts ("** TEST PASSED **\n");
    } else {
    puts ("** TEST FAILED **\n");
    }

    UartEndSimulation();
    return 0;
}

/* --------------------------------------------------------------- */
/*  I2C receive test                                               */
/* --------------------------------------------------------------- */

int i2c_rx_test(CMSDK_I2C_TypeDef *CMSDK_I2C){
	int return_val=0;
	int err_code=0;	
	int rx_data[2];
	if (CMSDK_I2C==CMSDK_I2C0){	
		puts("***I2C0 slave set as Receiver***");
		i2c0_irq_occurred = 0;
     		i2c0_err_irq_occurred = 0;
		NVIC_EnableIRQ(I2C0_Event_IRQn);//Enable NVIC interrupt for I2C event
    		NVIC_EnableIRQ(I2C0_Error_IRQn);//Enable NVIC interrupt for I2C error
	}
	else if (CMSDK_I2C==CMSDK_I2C1){	
		puts("***I2C1 slave set as Receiver***");
		i2c1_irq_occurred = 0;
     		i2c1_err_irq_occurred = 0;
		NVIC_EnableIRQ(I2C1_Event_IRQn);//Enable NVIC interrupt for I2C event
    		NVIC_EnableIRQ(I2C1_Error_IRQn);//Enable NVIC interrupt for I2C error
	}

	puts("**7-bit addressing mode**");
	puts("**standard mode**");

//configure clock frequency 20KHz standard mode
	CMSDK_I2C->I2C_CR2 = (1 << CMSDK_I2C_CR2_FREQDIV_Pos);
//configure interrupt
 	CMSDK_I2C->I2C_CR2 |= (CMSDK_I2C_CR2_BUF_INTEN_Msk | CMSDK_I2C_CR2_EVT_INTEN_Msk | CMSDK_I2C_CR2_ERR_INTEN_Msk);
//enable i2c
	CMSDK_I2C->I2C_CR1 = CMSDK_I2C_CR1_PE_Msk;
//set i2c slave own address 7-bit
	CMSDK_I2C->I2C_OAR = 0x000000A0;
//set ack bit to enable acknowlwdgement
	CMSDK_I2C->I2C_CR1 |= CMSDK_I2C_CR1_ACK_Msk;
//start from master
//wait for SR ADDR match interrupt
	wait_interrupt(CMSDK_I2C);
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[0] = read_data;	
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[1] = read_data;
//wait for stop condition interrupt
	wait_interrupt(CMSDK_I2C);
	if(((CMSDK_I2C->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk) >> CMSDK_I2C_SR_ACK_FAIL_Pos) == 0) {
		puts("stop detected, with ACK!");
	}	
	else {
		err_code++;
	}
//Data Check
	if(rx_data[0] != 0x00000002) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}
	if(rx_data[1] != 0x00000044) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}

	puts("**10-bit addressing mode**");
	puts("**high speed mode**");

//configure clock frequency 600KHz high speed mode
	CMSDK_I2C->I2C_CR2 = (CMSDK_I2C->I2C_CR2 & ~CMSDK_I2C_CR2_FREQDIV_Msk) | (0x29 << CMSDK_I2C_CR2_FREQDIV_Pos);
// enable i2c
	CMSDK_I2C->I2C_CR1 = CMSDK_I2C_CR1_PE_Msk;
// set i2c slave own address 10-bit
	CMSDK_I2C->I2C_OAR = 0x00000141;
// set ack bit to enable acknowlwdgement, nostrech bit to disable clock stretching
	CMSDK_I2C->I2C_CR1 |= (CMSDK_I2C_CR1_ACK_Msk | CMSDK_I2C_CR1_NOSTRETCH_Msk);
//start from master
//wait for SR ADDR match interrupt
	wait_interrupt(CMSDK_I2C);
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[0] = read_data;
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[1] = read_data;
//wait for stop condition interrupt
	wait_interrupt(CMSDK_I2C);	
	if(((CMSDK_I2C->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk) >> CMSDK_I2C_SR_ACK_FAIL_Pos) == 0) {
		puts("stop detected, with ACK!");
	}	
	else {
		err_code++;
	}
//Data Check
	if(rx_data[0] != 0x000000bc) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}
	if(rx_data[1] != 0x00000044) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}

	puts("**general call mode**");
	puts("**fast mode**");
//configure clock frequency 110KHz high speed mode
	CMSDK_I2C->I2C_CR2 = (CMSDK_I2C->I2C_CR2 & ~CMSDK_I2C_CR2_FREQDIV_Msk) | (0xA << CMSDK_I2C_CR2_FREQDIV_Pos);
// enable i2c
	CMSDK_I2C->I2C_CR1 = (CMSDK_I2C_CR1_PE_Msk | CMSDK_I2C_CR1_ENGC_Msk);
// set ack bit to enable acknowlwdgement
	CMSDK_I2C->I2C_CR1 |= CMSDK_I2C_CR1_ACK_Msk;
//start from master
//wait for SR ADDR match interrupt
	wait_interrupt(CMSDK_I2C);
//check for gencall status
	if(((CMSDK_I2C->I2C_STS & CMSDK_I2C_SR_GENCALL_Msk) >> CMSDK_I2C_SR_GENCALL_Pos) != 1)	err_code++;
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[0] = read_data;
//wait for SR RXNE
	wait_interrupt(CMSDK_I2C);
//Read data from DR
	rx_data[1] = read_data;
//wait for stop condition interrupt
	wait_interrupt(CMSDK_I2C);	
	if(((CMSDK_I2C->I2C_STS & CMSDK_I2C_SR_ACK_FAIL_Msk) >> CMSDK_I2C_SR_ACK_FAIL_Pos) == 0) {
		puts("stop detected, with ACK!");
	}	
	else {
		err_code++;
	}
//Data Check
	if(rx_data[0] != 0x00000002) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}
	if(rx_data[1] != 0x00000044) {
		puts("incorrect data received!");
		err_code++;
	}
	else {
		puts ("PASS slave received");
	}

	NVIC_DisableIRQ(I2C0_Event_IRQn);//Disable NVIC interrupt for I2C event
    	NVIC_DisableIRQ(I2C0_Error_IRQn);//Disable NVIC interrupt for I2C error

	NVIC_DisableIRQ(I2C1_Event_IRQn);//Disable NVIC interrupt for I2C event
    	NVIC_DisableIRQ(I2C1_Error_IRQn);//Disable NVIC interrupt for I2C error

	/* Generate return value */
  	if (err_code != 0) {
   	 puts ("ERROR : i2c rx test failed");
    	 return_val=1;
    	 err_code = 0;
    	}

  return(return_val);
}

int wait_interrupt(CMSDK_I2C_TypeDef *CMSDK_I2C) {
//wait for interrupt
	if (CMSDK_I2C==CMSDK_I2C0){
	    while(i2c0_irq_occurred == 0);
	    i2c0_irq_occurred = 0;
	}
	if (CMSDK_I2C==CMSDK_I2C1){
	    while(i2c1_irq_occurred == 0);	
	    i2c1_irq_occurred = 0;
	}
  return 0;
}
